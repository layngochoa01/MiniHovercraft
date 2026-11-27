#include "pid.h"
#include <math.h>

float Pid::update(float err, float rate, float dt) {
  float integNew = integ_ + err * dt;
  float uRaw = kp_ * err + ki_ * integNew - kd_ * rate;   // D tren phep do: khong giat khi doi huong dat
  float u = uRaw > uLim_ ? uLim_ : (uRaw < -uLim_ ? -uLim_ : uRaw);
  if (u == uRaw && fabsf(err) < iZone_) integ_ = integNew; // chi tich phan khi chua bao hoa va sai so nho
  return u;
}
