
#include "tests.h"
#include "config.h"

#if TEST_MODE == 0
namespace tests { void begin() {} void loop() {} }
#else

#include "motors.h"
#include "esp_system.h"

namespace {
  const char *resetName() {
    switch (esp_reset_reason()) {
      case ESP_RST_POWERON:  return "BAT NGUON";
      case ESP_RST_BROWNOUT: return "BROWNOUT (sut ap nguon!)";
      case ESP_RST_SW:       return "RESET PHAN MEM";
      case ESP_RST_PANIC:    return "LOI CHUONG TRINH";
      case ESP_RST_INT_WDT: case ESP_RST_TASK_WDT: case ESP_RST_WDT: return "WATCHDOG";
      case ESP_RST_EXT:      return "NUT EN";
      default:               return "KHAC";
    }
  }
  [[maybe_unused]] void ledBlink(uint32_t periodMs) { digitalWrite(PIN_LED, (millis() / (periodMs / 2)) % 2); }
}
#if TEST_MODE == 1 || TEST_MODE == 2
namespace {
#if TEST_MODE == 1
  constexpr int PIN_A = PIN_LIFT1, PIN_B = PIN_LIFT2;
  const char *NAME_A = "NANG 1 (GPIO25)", *NAME_B = "NANG 2 (GPIO26)";
#else
  constexpr int PIN_A = PIN_THR_L, PIN_B = PIN_THR_R;
  const char *NAME_A = "DAY TRAI (GPIO32)", *NAME_B = "DAY PHAI (GPIO33)";
#endif
  struct Step { float a, b; uint32_t ms; };
  // LED nhay nhanh 5 s -> A chay 4 muc -> nghi -> B chay 4 muc -> nghi -> ca hai -> tat
  const Step SEQ[] = {
    {0.0f, 0.0f, 15000},                                   // dem nguoc: bo tay ra xa canh quat
    {0.2f, 0.0f, 3000}, {0.4f, 0.0f, 3000}, {0.6f, 0.0f, 3000}, {0.8f, 0.0f, 3000},
    {0.0f, 0.0f, 3000},                                   // A phai DUNG HAN (kiem tra MOSFET tat)
    {0.0f, 0.2f, 3000}, {0.0f, 0.4f, 3000}, {0.0f, 0.6f, 3000}, {0.0f, 0.8f, 3000},
    {0.0f, 0.0f, 3000},                                   // B phai DUNG HAN
    {0.5f, 0.5f, 4000},                                   // ca hai cung chay
  };
  constexpr int N = sizeof(SEQ) / sizeof(SEQ[0]);
  int idx = -1; uint32_t t0 = 0; float dA = 0, dB = 0;

  void apply(float a, float b) {
    dA = a; dB = b; motors::setRaw(PIN_A, a); motors::setRaw(PIN_B, b);
    Serial.printf("[T%d] %s = %3.0f%%   %s = %3.0f%%\n", TEST_MODE, NAME_A, a * 100, NAME_B, b * 100);
  }
  void startSeq() { idx = 0; t0 = millis(); apply(SEQ[0].a, SEQ[0].b); Serial.println("     Dem nguoc 5 s - bo tay ra xa canh quat"); }
}

namespace tests {
  void begin() {
    pinMode(PIN_LED, OUTPUT); Serial.setTimeout(20);
    Serial.printf("\n=== TEST %d: %s + %s ===\n", TEST_MODE, NAME_A, NAME_B);
    Serial.printf("Ly do khoi dong: %s\n", resetName());
    Serial.println("Tu chay kich ban. Lenh Serial (neu cam USB): a P | b P (P = 0..100 %) | r = chay lai | s = dung");
    startSeq();
  }
  void loop() {
    if (Serial.available()) {
      String line = Serial.readStringUntil('\n'); line.trim();
      char c = line.length() ? line.charAt(0) : 0; float v = constrain(line.substring(1).toFloat(), 0.0f, 100.0f) / 100.0f;
      if (c == 's')      { idx = N; apply(0, 0); Serial.println("     DUNG"); }
      else if (c == 'r') { startSeq(); }
      else if (c == 'a') { idx = N; apply(v, dB); }
      else if (c == 'b') { idx = N; apply(dA, v); }
    }
    if (idx >= 0 && idx < N && millis() - t0 >= SEQ[idx].ms) {
      idx++; t0 = millis();
      if (idx < N) apply(SEQ[idx].a, SEQ[idx].b);
      else { apply(0, 0); Serial.println("     XONG. Bam nut EN (hoac go r) de chay lai."); }
    }
    // LED: nhay nhanh = dem nguoc, sang = dong co dang chay, nhay cham = nghi / xong
    if (idx == 0) ledBlink(200);
    else if (dA > 0 || dB > 0) digitalWrite(PIN_LED, HIGH);
    else ledBlink(1000);
  }
}

// =====================================================================================
//  TEST 3 / TEST 4 : Wi-Fi (3 = chi nhan du lieu, 4 = them bat/tat tung dong co)
// =====================================================================================
#elif TEST_MODE == 3 || TEST_MODE == 4
#include <WiFi.h>
#include <WebServer.h>

namespace {
  WebServer server(80);
  constexpr uint32_t LINK_TIMEOUT_MS = 1000;        // test 4: mat lenh qua 1 s -> tat het dong co
  const int   PINS[4]  = {PIN_LIFT1, PIN_LIFT2, PIN_THR_L, PIN_THR_R};
  float       duty[4]  = {0, 0, 0, 0};
  uint32_t    pkts = 0, lost = 0, gapMax = 0, gapOver = 0, lastMs = 0, stops = 0, lastPrint = 0;
  long        lastSeq = -1;

  const char PAGE[] PROGMEM = R"HTML(<!doctype html><html><head><meta charset=utf-8>
<meta name=viewport content="width=device-width,initial-scale=1">
<style>body{font-family:sans-serif;margin:12px;max-width:560px}
.row{display:flex;align-items:center;gap:8px;margin:10px 0}
.row b{width:120px}.row input{flex:1}
button{font-size:17px;padding:10px 14px;border-radius:8px;border:1px solid #888;background:#fff}
button.on{background:#2e9a4b;color:#fff;border-color:#2e9a4b}
#stop{width:100%;height:54px;background:#c0392b;color:#fff;border:none;font-size:21px}
pre{background:#111;color:#0f0;padding:8px;font-size:14px;white-space:pre-wrap}
</style></head><body>
<h3 id=h></h3>
<div id=mot></div>
<button id=stop>TAT HET</button>
<pre id=tel>dang ket noi...</pre>
<script>
const MODE=__MODE__, NAMES=['Nang 1 (25)','Nang 2 (26)','Day trai (32)','Day phai (33)'];
const $=id=>document.getElementById(id);
$('h').textContent = MODE==3 ? 'Test 3: Wi-Fi nhan du lieu' : 'Test 4: Wi-Fi bat/tat tung dong co';
let on=[0,0,0,0], pct=[30,30,30,30], seq=0, busy=false, rtt=0, rttMax=0, fail=0;
if(MODE==4){ NAMES.forEach((n,i)=>{ const d=document.createElement('div'); d.className='row';
  d.innerHTML=`<b>${n}</b><button id=b${i}>TAT</button><input id=s${i} type=range min=0 max=100 value=30><span id=v${i}>30%</span>`;
  $('mot').appendChild(d);
  $('b'+i).onclick=()=>{ on[i]=on[i]?0:1; $('b'+i).textContent=on[i]?'BAT':'TAT'; $('b'+i).className=on[i]?'on':''; };
  $('s'+i).oninput=e=>{ pct[i]=+e.target.value; $('v'+i).textContent=pct[i]+'%'; }; }); }
else $('stop').style.display='none';
$('stop').onclick=()=>{ on=[0,0,0,0]; for(let i=0;i<4;i++){ $('b'+i).textContent='TAT'; $('b'+i).className=''; } };
async function tick(){ if(busy) return; busy=true;
  const d=on.map((o,i)=>o?pct[i]:0).join(','), t0=performance.now();
  const ctl=new AbortController(), tm=setTimeout(()=>ctl.abort(),500);
  try{ const j=await (await fetch(`/d?seq=${seq++}&d=${d}`,{signal:ctl.signal,cache:'no-store'})).json();
    rtt=Math.round(performance.now()-t0); rttMax=Math.max(rttMax,rtt);
    $('tel').textContent=`DA KET NOI\nESP32 chay duoc: ${(j.up/1000).toFixed(0)} s   (so nay ve 0 = ESP32 bi reset)\nLy do khoi dong: ${j.rst}\n`+
     `Goi ESP32 nhan: ${j.pk}   mat: ${j.lost}\nKhoang trong lon nhat: ${j.gap} ms   so lan > ${j.fsms} ms: ${j.over}\n`+
     `Thoi gian di-ve: ${rtt} ms (max ${rttMax})   loi gui: ${fail}\n`+
     (MODE==4?`Duty ESP32 dang xuat: ${j.d.join(' / ')} %\nSo lan tu tat do mat lenh: ${j.stops}`:'');
  }catch(e){ fail++; $('tel').textContent='MAT KET NOI (loi gui: '+fail+')'; }
  clearTimeout(tm); busy=false; }
setInterval(tick,50);
</script></body></html>)HTML";

  void handleData() {
    uint32_t now = millis();
    long seq = server.arg("seq").toInt();
    if (lastMs) { uint32_t g = now - lastMs; if (g > gapMax) gapMax = g; if (g > FAILSAFE_MS) gapOver++; }
    if (lastSeq >= 0 && seq > lastSeq + 1) lost += seq - lastSeq - 1;
    lastSeq = seq; lastMs = now; pkts++;
    digitalWrite(PIN_LED, pkts % 2);                      // LED doi trang thai moi goi nhan duoc
#if TEST_MODE == 4
    String d = server.arg("d"); int from = 0;
    for (int i = 0; i < 4; i++) {
      int comma = d.indexOf(',', from);
      String tok = comma < 0 ? d.substring(from) : d.substring(from, comma);
      float v = constrain(tok.toFloat(), 0.0f, 100.0f) / 100.0f;
      if (v != duty[i]) { duty[i] = v; motors::setRaw(PINS[i], v); Serial.printf("[T4] GPIO%d = %.0f%%\n", PINS[i], v * 100); }
      from = comma < 0 ? d.length() : comma + 1;
    }
#endif
    char js[320];
    snprintf(js, sizeof(js),
      "{\"up\":%lu,\"rst\":\"%s\",\"pk\":%lu,\"lost\":%lu,\"gap\":%lu,\"over\":%lu,\"fsms\":%lu,\"stops\":%lu,\"d\":[%.0f,%.0f,%.0f,%.0f]}",
      (unsigned long)now, resetName(), (unsigned long)pkts, (unsigned long)lost, (unsigned long)gapMax, (unsigned long)gapOver,
      (unsigned long)FAILSAFE_MS, (unsigned long)stops, duty[0] * 100, duty[1] * 100, duty[2] * 100, duty[3] * 100);
    server.send(200, "application/json", js);
  }
}

namespace tests {
  void begin() {
    pinMode(PIN_LED, OUTPUT);
    Serial.printf("\n=== TEST %d: Wi-Fi %s ===\nLy do khoi dong: %s\n", TEST_MODE, TEST_MODE == 3 ? "nhan du lieu" : "+ 4 dong co", resetName());
    WiFi.softAP(WIFI_SSID, WIFI_PASS);
    WiFi.setTxPower(WIFI_POWER_8_5dBm); 
    server.on("/", []() { String p = FPSTR(PAGE); p.replace("__MODE__", String(TEST_MODE)); server.send(200, "text/html", p); });
    server.on("/d", handleData);
    server.begin();
    Serial.printf("Noi Wi-Fi %s / %s roi mo http://192.168.4.1\n", WIFI_SSID, WIFI_PASS);
  }
  void loop() {
    server.handleClient();
    uint32_t now = millis();
#if TEST_MODE == 4
    bool any = duty[0] > 0 || duty[1] > 0 || duty[2] > 0 || duty[3] > 0;
    if (any && now - lastMs > LINK_TIMEOUT_MS) {            // an toan: mat lenh -> tat het
      for (int i = 0; i < 4; i++) { duty[i] = 0; motors::setRaw(PINS[i], 0); }
      stops++; Serial.printf("[T4] !!! MAT LENH %lu ms -> TAT HET DONG CO\n", (unsigned long)(now - lastMs));
    }
#endif
    if (now - lastPrint >= 1000) {
      lastPrint = now;
      Serial.printf("[T%d] may noi: %d | goi: %lu | mat: %lu | khoang trong max: %lu ms | >%lu ms: %lu lan\n", TEST_MODE,
                    WiFi.softAPgetStationNum(), (unsigned long)pkts, (unsigned long)lost, (unsigned long)gapMax,
                    (unsigned long)FAILSAFE_MS, (unsigned long)gapOver);
    }
  }
}

// =====================================================================================
//  TEST 5 : MPU6050 rieng - hieu chuan, do nhieu, thu bo loc (Serial 921600, cam USB)
// =====================================================================================
#elif TEST_MODE == 5
#include "mpu6050.h"

namespace {
  enum class St { RESET, PATH, CFG, SETTLE, CAL, RUN, ERR };
  St st = St::RESET;
  constexpr uint32_t PERIOD_US = 1000000 / CTRL_HZ;       // cung nhip voi vong dieu khien that
  uint32_t tMs = 0, nextUs = 0, t0Ms = 0, n = 0, calN = 0, i2cFail = 0;
  uint8_t  dlpf = MPU_DLPF_CFG;
  float    bias = 0, psi = 0, rateF = 0, fcHz = 0, alpha = 1.0f;   // fcHz = 0: khong loc phan mem
  double   cSum = 0, cSq = 0;
  double   sR = 0, qR = 0, sF = 0, qF = 0; float mn = 1e9f, mx = -1e9f; uint32_t sN = 0;
  bool     csv = false;

  void setCutoff(float hz) {
    fcHz = hz;
    alpha = hz <= 0 ? 1.0f : CTRL_DT / (1.0f / (2.0f * PI * hz) + CTRL_DT);   // EMA bac 1
    Serial.printf("# Loc phan mem: %s (fc = %.1f Hz, alpha = %.3f)\n", hz <= 0 ? "TAT" : "EMA", hz, alpha);
  }
  void startCal() { cSum = cSq = 0; calN = 0; st = St::CAL; nextUs = micros(); Serial.println("# HIEU CHUAN 2 s - giu xe dung yen"); }
  void help() { Serial.println("# Lenh: c = hieu chuan lai | l = bat/tat log CSV | f HZ = tan so cat EMA (0 = tat) | d N = DLPF 0..6"); }
}

namespace tests {
  void begin() {
    pinMode(PIN_LED, OUTPUT); Serial.setTimeout(20);
    Serial.printf("\n=== TEST 5: MPU6050 ===\nLy do khoi dong: %s\n", resetName());
    mpu::begin(); mpu::reset(); tMs = millis(); st = St::RESET;
  }
  void loop() {
    if (Serial.available()) {
      String line = Serial.readStringUntil('\n'); line.trim();
      char c = line.length() ? line.charAt(0) : 0; float v = line.substring(1).toFloat();
      if (c == 'c' && (st == St::RUN || st == St::CAL)) startCal();
      else if (c == 'l') { csv = !csv; if (csv) Serial.println("ms,gz_raw,rate_dps,rate_loc_dps,psi_deg"); else Serial.println("# log CSV TAT"); }
      else if (c == 'f') setCutoff(v);
      else if (c == 'd') { dlpf = constrain((int)v, 0, 6); bool ok = mpu::configure(dlpf, MPU_FS_SEL); Serial.printf("# DLPF_CFG = %d -> %s\n", dlpf, ok ? "OK" : "LOI"); if (ok) startCal(); }
      else if (c) help();
    }
    switch (st) {
      case St::RESET:  if (millis() - tMs >= 100) { mpu::signalPathReset(); tMs = millis(); st = St::PATH; } break;
      case St::PATH:   if (millis() - tMs >= 100) st = St::CFG; break;
      case St::CFG: {
        bool who = mpu::whoAmIOk(), cfg = who && mpu::configure(dlpf, MPU_FS_SEL);
        Serial.printf("# WHO_AM_I %s | cau hinh (DLPF=%d, FS=%d) %s\n", who ? "OK (0x68)" : "SAI", dlpf, MPU_FS_SEL, cfg ? "OK" : "LOI");
        tMs = millis();
        if (cfg) st = St::SETTLE; else { st = St::ERR; Serial.println("# LOI: kiem tra day SDA=21, SCL=22, VCC=3V3, GND. Thu lai sau 1 s"); }
        break;
      }
      case St::SETTLE: if (millis() - tMs >= 100) { help(); startCal(); } break;
      case St::ERR:    ledBlink(200); if (millis() - tMs >= 1000) { mpu::reset(); tMs = millis(); st = St::RESET; } break;

      case St::CAL:
        ledBlink(200);
        if ((int32_t)(micros() - nextUs) < 0) break;
        nextUs += PERIOD_US;
        { int16_t raw; if (!mpu::readGzRaw(raw)) { i2cFail++; break; }
          double g = raw / mpu::lsbPerDps(); cSum += g; cSq += g * g;
          if (++calN >= CALIB_MS * CTRL_HZ / 1000) {
            double mean = cSum / calN, sd = sqrt(fmax(0.0, cSq / calN - mean * mean));
            Serial.printf("# Hieu chuan: n=%lu bias=%+.4f deg/s nhieu(sd)=%.4f deg/s\n", (unsigned long)calN, mean, sd);
            if (sd > CALIB_MAX_STD) { Serial.println("# Nhieu qua lon (xe bi dong?) - hieu chuan lai"); startCal(); break; }
            bias = mean; psi = 0; rateF = 0; n = 0; sN = 0; sR = qR = sF = qF = 0; mn = 1e9f; mx = -1e9f;
            t0Ms = millis(); st = St::RUN;
            Serial.println("# Moi giay in 1 dong thong ke. Go l de xem tung mau (CSV).");
          } }
        break;

      case St::RUN:
        digitalWrite(PIN_LED, HIGH);
        if ((int32_t)(micros() - nextUs) < 0) break;
        nextUs += PERIOD_US;
        { int16_t raw;
          if (!mpu::readGzRaw(raw)) { i2cFail++; Serial.printf("# [I2C] doc hong (tong %lu)\n", (unsigned long)i2cFail); break; }
          float rate = GYRO_SIGN * (raw / mpu::lsbPerDps() - bias);
          rateF += alpha * (rate - rateF);                      // loc EMA
          psi += rate * CTRL_DT;
          sR += rate; qR += (double)rate * rate; sF += rateF; qF += (double)rateF * rateF;
          if (rate < mn) mn = rate; if (rate > mx) mx = rate; sN++;
          if (csv) Serial.printf("%lu,%d,%.3f,%.3f,%.3f\n", (unsigned long)(millis() - t0Ms), raw, rate, rateF, psi);
          if (++n % CTRL_HZ == 0) {
            double mR = sR / sN, dR = sqrt(fmax(0.0, qR / sN - mR * mR)), mF = sF / sN, dF = sqrt(fmax(0.0, qF / sN - mF * mF));
            Serial.printf("# t=%3lus | THO: tb=%+.3f sd=%.3f min=%+.2f max=%+.2f | LOC: tb=%+.3f sd=%.3f | psi=%+.2f deg | i2c hong=%lu\n",
                          (unsigned long)(n / CTRL_HZ), mR, dR, mn, mx, mF, dF, psi, (unsigned long)i2cFail);
            sN = 0; sR = qR = sF = qF = 0; mn = 1e9f; mx = -1e9f;
          } }
        break;
    }
  }
}
#endif   // cac che do test
#endif   // TEST_MODE != 0