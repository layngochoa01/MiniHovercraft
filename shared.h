// shared.h - du lieu dung chung giua task dieu khien (core 1) va task web (core 0)
#pragma once
#include <Arduino.h>

enum class State : uint8_t { INIT, ERROR_SENSOR, IDLE, CALIB, READY, LIFT, RUN, STOPPING };

struct Command {               // web -> dieu khien
  bool     arm      = false;
  float    throttle = 0;       // 0..1
  float    yaw      = 0;       // -1..1
  bool     start    = false;   // nut START: bat quat nang sau khi hieu chuan xong
  bool     kill     = false;   // nut DUNG: tat het ngay lap tuc
  uint32_t lastMs   = 0;       // thoi diem nhan lenh cuoi (failsafe)
};

struct Telemetry {             // dieu khien -> web
  State    state = State::INIT;
  float    psi = 0, psiSet = 0, rate = 0, u = 0;
  float    dutyL = 0, dutyR = 0, dutyLift = 0, bias = 0;
  uint32_t execMaxUs = 0, overruns = 0, failsafes = 0;
  char     msg[64] = "";
};

struct Gains { float kp, ki, kd; };

extern portMUX_TYPE  gMux;     // khoa ngan khi chep du lieu giua 2 core
extern Command       gCmd;
extern Telemetry     gTel;
extern Gains         gGains;
extern volatile bool gGainsChanged;
extern volatile bool gPidOn;      // chi doi tu trang /test (so sanh co / khong PID)

const char *stateName(State s);
