#include "control.h"
#include "config.h"
#include "shared.h"
#include "mpu6050.h"
#include "motors.h"
#include "pid.h"
#include "logger.h"

namespace {
  // ---------- Timer -> task ----------
  hw_timer_t       *timer = nullptr;
  SemaphoreHandle_t tickSem = nullptr;
  volatile uint32_t isrTicks = 0;
  void IRAM_ATTR onTimer() {
    isrTicks = isrTicks + 1;
    BaseType_t woken = pdFALSE;
    xSemaphoreGiveFromISR(tickSem, &woken);
    if (woken) portYIELD_FROM_ISR();
  }

  // ---------- Trang thai noi bo ----------
  enum class Step : uint8_t { RESET_WAIT, PATH_WAIT, CONFIG, SETTLE, RUNNING };
  constexpr uint32_t TICKS_100MS = CTRL_HZ / 10;
  constexpr uint32_t CALIB_TICKS = CALIB_MS * CTRL_HZ / 1000;
  constexpr uint32_t LIFT_TICKS  = LIFT_RAMP_MS * CTRL_HZ / 1000;
  constexpr uint32_t LOG_DIV     = CTRL_HZ / LOG_HZ;

  Step     step = Step::RESET_WAIT;
  State    state = State::INIT;
  uint32_t wait = 0, k = 0, logDiv = 0, i2cErr = 0;
  double   cSum = 0, cSq = 0;
  float    bias = 0, psi = 0, psiSet = 0, rate = 0, u = 0;
  bool     needRelease = false;          // sau failsafe/DISARM phai nha ARM roi bam lai
  bool     startSeenLow = false;         // START phai duoc bam moi (canh len) khi da SAN SANG
  uint32_t execMaxUs = 0, overruns = 0, failsafes = 0;
  char     msg[64] = "Dang khoi dong";
  Pid      pid;

  void setMsg(const char *m) { strncpy(msg, m, sizeof(msg) - 1); msg[sizeof(msg) - 1] = 0; Serial.printf("[%s] %s\n", stateName(state), m); }
  void goState(State s) { state = s; k = 0; Serial.printf("-> %s\n", stateName(s)); }
  float liftAtStop = 0;
  // ---- chan doan (log ra Serial) ----
  float cMin = 1e9f, cMax = -1e9f;   // khoang gia tri gyro luc hieu chuan
  uint32_t i2cFails = 0;             // tong so lan doc I2C hong
  void reportStop(const char *why) {
    Serial.printf("[STOP] ly do: %s | psi=%.1f rate=%.2f u=%.3f dutyL=%.2f dutyR=%.2f lift=%.2f i2cFail=%lu\n",
                  why, psi, rate, u, motors::dutyL(), motors::dutyR(), motors::dutyLift(), (unsigned long)i2cFails);
  }
  // Dung khan cap (nut DUNG): tat het ngay
  void hardStop(const char *why) { reportStop(why); motors::stopAll(); pid.reset(); needRelease = true; goState(State::IDLE); setMsg(why); }
  // Dung binh thuong (DISARM, failsafe, loi cam bien): tat day ngay, giu nang roi ha dan
  void softStop(const char *why) {
    reportStop(why);
    motors::stopThrust(); pid.reset(); needRelease = true;
    liftAtStop = motors::dutyLift(); goState(State::STOPPING); setMsg(why);
  }

  // Doc gyro -> toc do quay (deg/s, da tru bias, dung dau). false neu loi I2C lien tiep
  bool readRate() {
    int16_t raw;
    if (!mpu::readGzRaw(raw)) { i2cFails++; Serial.printf("[I2C] doc hong lan %lu (lien tiep %lu) luc %lu ms\n", (unsigned long)i2cFails, (unsigned long)(i2cErr+1), (unsigned long)millis()); return ++i2cErr < 10; }
    i2cErr = 0;
    rate = GYRO_SIGN * (raw / mpu::lsbPerDps() - bias);
    return true;
  }

  // Kiem tra chung khi dong co dang chay: DISARM, mat ket noi, loi cam bien
  bool safetyOk(const Command &c) {
    if (millis() - c.lastMs > FAILSAFE_MS) {
      failsafes++;
      char m[64]; snprintf(m, sizeof(m), "FAILSAFE: mat lenh %lu ms", (unsigned long)(millis() - c.lastMs));
      softStop(m); return false;
    }
    if (!c.arm) { softStop("DISARM"); return false; }
    return true;
  }

  // ---------- Khoi dong MPU6050 bang dem tick (khong delay) ----------
  void initStep() {
    switch (step) {
      case Step::RESET_WAIT: if (wait == 0) { mpu::reset(); wait = TICKS_100MS; }
                             else if (--wait == 0) { mpu::signalPathReset(); wait = TICKS_100MS; step = Step::PATH_WAIT; } break;
      case Step::PATH_WAIT:  if (--wait == 0) step = Step::CONFIG; break;
      case Step::CONFIG:
        if (mpu::whoAmIOk() && mpu::configure(MPU_DLPF_CFG, MPU_FS_SEL)) { wait = TICKS_100MS; step = Step::SETTLE; }
        else { state = State::ERROR_SENSOR; setMsg("Khong cau hinh duoc MPU6050 - thu lai sau 1 s"); wait = CTRL_HZ; step = Step::SETTLE; }
        break;
      case Step::SETTLE:
        if (--wait == 0) {
          if (state == State::ERROR_SENSOR) { step = Step::RESET_WAIT; wait = 0; }
          else { step = Step::RUNNING; goState(State::IDLE); setMsg("San sang - bam ARM (ga = 0)"); }
        }
        break;
      case Step::RUNNING: break;
    }
  }

  // ---------- Moi chu ky dieu khien ----------
  void tick() {
    if (gGainsChanged) {
      portENTER_CRITICAL(&gMux); Gains g = gGains; gGainsChanged = false; portEXIT_CRITICAL(&gMux);
      pid.setGains(g.kp, g.ki, g.kd);
    }
    Command c;
    portENTER_CRITICAL(&gMux); c = gCmd; portEXIT_CRITICAL(&gMux);
    bool linkOk = millis() - c.lastMs <= FAILSAFE_MS;
    if (!c.arm) needRelease = false;

    if (step != Step::RUNNING) { initStep(); return; }
    if (c.kill && state != State::IDLE) { hardStop("DUNG KHAN CAP"); return; }

    switch (state) {
      case State::IDLE:
        motors::stopAll();
        if (c.arm && linkOk && !needRelease && !c.kill) {
          if (c.throttle > 0.05f) { needRelease = true; setMsg("Ha ga ve 0 roi ARM lai"); break; }
          cSum = cSq = 0; cMin = 1e9f; cMax = -1e9f; goState(State::CALIB); setMsg("Hieu chuan - giu xe dung yen");
        }
        break;

      case State::CALIB: {
        if (!safetyOk(c)) break;
        int16_t raw;
        if (!mpu::readGzRaw(raw)) { if (++i2cErr >= 10) softStop("Loi doc MPU6050"); break; }
        i2cErr = 0;
        float g = raw / mpu::lsbPerDps(); cSum += g; cSq += (double)g * g;
        if (g < cMin) cMin = g; if (g > cMax) cMax = g;
        if (k % 100 == 0) Serial.printf("[CAL] k=%lu raw=%d gz=%+.3f deg/s\n", (unsigned long)k, raw, g);
        if (++k >= CALIB_TICKS) {
          double mean = cSum / k, sd = sqrt(fmax(0.0, cSq / k - mean * mean));
          Serial.printf("[CAL] xong: n=%lu mean=%+.4f sd=%.4f min=%.3f max=%.3f\n", (unsigned long)k, mean, sd, cMin, cMax);
          if (sd > CALIB_MAX_STD) { cSum = cSq = 0; k = 0; setMsg("Xe dang bi dong - hieu chuan lai"); break; }
          bias = mean; psi = psiSet = 0; pid.reset();
          char b[64]; snprintf(b, sizeof(b), "Bias %+.3f deg/s - kiem tra bao roi bam START", bias);
          startSeenLow = false; goState(State::READY); setMsg(b);
        }
        break;
      }

      case State::READY:                          // dong co TAT, cho nguoi lai kiem tra bao + bam START
        if (!safetyOk(c)) break;
        motors::stopAll();
        if (!readRate()) { softStop("Loi doc MPU6050"); break; }
        if (!c.start) startSeenLow = true;
        if (c.start && startSeenLow) { psi = psiSet = 0; pid.reset(); goState(State::LIFT); setMsg("Quat nang dang tang dan"); }
        break;

      case State::LIFT:
        if (!safetyOk(c)) break;
        if (!readRate()) { softStop("Loi doc MPU6050"); break; }
        psi += rate * CTRL_DT; psiSet = psi;
        motors::setLift(LIFT_DUTY * (float)(++k) / LIFT_TICKS);
        if (k >= LIFT_TICKS) { goState(State::RUN); setMsg("Dang chay"); }
        break;

      case State::RUN: {
        if (!safetyOk(c)) break;
        if (!readRate()) { softStop("Loi doc MPU6050"); break; }
        psi += rate * CTRL_DT;
        float base = constrain(c.throttle, 0.0f, 1.0f) * BASE_MAX;
        if (gPidOn) {
          psiSet += constrain(c.yaw, -1.0f, 1.0f) * YAW_RATE_MAX * CTRL_DT;
          psiSet = constrain(psiSet, psi - MAX_ERR_DEG, psi + MAX_ERR_DEG);
          u = pid.update(psiSet - psi, rate, CTRL_DT);
        } else {                                   // che do tay: khong PID, de so sanh
          u = constrain(c.yaw, -1.0f, 1.0f) * U_LIM;
          psiSet = psi; pid.reset();
        }
        motors::setThrust(base + u, base - u);
        motors::setLift(LIFT_DUTY);
        if (++logDiv >= LOG_DIV) {
          logDiv = 0;
          logger::push({millis(), psi, psiSet, rate, u,
                        (uint16_t)(motors::dutyL() * 1000), (uint16_t)(motors::dutyR() * 1000)});
        }
        break;
      }

      case State::STOPPING: {
        uint32_t ms = (++k) * 1000 / CTRL_HZ;
        if (ms <= LIFT_HOLD_MS) motors::setLift(liftAtStop);
        else if (ms <= LIFT_HOLD_MS + LIFT_DOWN_MS)
          motors::setLift(liftAtStop * (1.0f - (float)(ms - LIFT_HOLD_MS) / LIFT_DOWN_MS));
        else { motors::stopAll(); goState(State::IDLE); }
        break;
      }

      case State::INIT: case State::ERROR_SENSOR: break;
    }
  }

  void publish() {
    portENTER_CRITICAL(&gMux);
    gTel.state = state; gTel.psi = psi; gTel.psiSet = psiSet; gTel.rate = rate; gTel.u = u;
    gTel.dutyL = motors::dutyL(); gTel.dutyR = motors::dutyR(); gTel.dutyLift = motors::dutyLift();
    gTel.bias = bias; gTel.execMaxUs = execMaxUs; gTel.overruns = overruns; gTel.failsafes = failsafes;
    memcpy(gTel.msg, msg, sizeof(msg));
    portEXIT_CRITICAL(&gMux);
  }

  void controlTask(void *) {
    uint32_t handled = isrTicks;
    for (;;) {
      xSemaphoreTake(tickSem, portMAX_DELAY);
      uint32_t now = isrTicks;
      if (now - handled > 1) overruns += now - handled - 1;   // bo lo nhip -> ghi nhan
      handled = now;
      uint32_t t0 = micros();
      tick();
      uint32_t ex = micros() - t0; if (ex > execMaxUs) execMaxUs = ex;
      publish();
    }
  }
}

namespace control {
  void begin() {
    pid.setGains(KP_DEFAULT, KI_DEFAULT, KD_DEFAULT);
    pid.setLimits(U_LIM, I_ZONE_DEG);
    mpu::begin();
    tickSem = xSemaphoreCreateBinary();
    xTaskCreatePinnedToCore(controlTask, "control", 4096, nullptr, configMAX_PRIORITIES - 2, nullptr, 1);
    timer = timerBegin(1000000);                       // 1 MHz
    timerAttachInterrupt(timer, &onTimer);
    timerAlarm(timer, 1000000 / CTRL_HZ, true, 0);     // ngat moi 5 ms
  }
}