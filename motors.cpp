#include "motors.h"
#include "config.h"

namespace {
  constexpr uint32_t DMAX = (1u << PWM_RES_BITS) - 1;
  float dL = 0, dR = 0, dLift = 0;

  void out(int pin, float duty) {
    duty = constrain(duty, 0.0f, 1.0f);
    ledcWrite(pin, (uint32_t)(duty * DMAX + 0.5f));
  }

  float deadband(float cmd) {
    if (cmd < 0.02f) return 0.0f;              
    return THR_DEADBAND + cmd * (1.0f - THR_DEADBAND);
  }
}

namespace motors {
  void begin() {
    const int pins[4] = {PIN_LIFT1, PIN_LIFT2, PIN_THR_L, PIN_THR_R};
    for (int p : pins) { ledcAttach(p, PWM_FREQ_HZ, PWM_RES_BITS); out(p, 0); }
  }
  void setLift(float duty) {
    dLift = constrain(duty, 0.0f, 1.0f);
    out(PIN_LIFT1, dLift > 0 ? dLift + LIFT_TRIM1 : 0);
    out(PIN_LIFT2, dLift > 0 ? dLift + LIFT_TRIM2 : 0);
  }
  void setThrust(float left, float right) {
    dL = deadband(left); dR = deadband(right);
    out(PIN_THR_L, dL); out(PIN_THR_R, dR);
  }
  void stopThrust() { setThrust(0, 0); }
  void stopAll()    { stopThrust(); setLift(0); }
  float dutyL()    { return dL; }
  float dutyR()    { return dR; }
  float dutyLift() { return dLift; }
  void setRaw(int pin, float duty) { out(pin, duty); }
}
