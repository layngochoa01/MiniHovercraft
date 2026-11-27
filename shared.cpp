#include "shared.h"
#include "config.h"

portMUX_TYPE  gMux = portMUX_INITIALIZER_UNLOCKED;
Command       gCmd;
Telemetry     gTel;
Gains         gGains = {KP_DEFAULT, KI_DEFAULT, KD_DEFAULT};
volatile bool gGainsChanged = false;
volatile bool gPidOn = true;

const char *stateName(State s) {
  switch (s) {
    case State::INIT:         return "INIT";
    case State::ERROR_SENSOR: return "LOI CAM BIEN";
    case State::IDLE:         return "IDLE";
    case State::CALIB:        return "HIEU CHUAN";
    case State::READY:        return "SAN SANG";
    case State::LIFT:         return "NANG";
    case State::RUN:          return "CHAY";
    case State::STOPPING:     return "DANG DUNG";
  }
  return "?";
}
