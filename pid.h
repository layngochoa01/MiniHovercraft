// pid.h - PID goc Yaw: khau D lay truc tiep tu gyro, chong bao hoa tich phan
#pragma once

class Pid {
public:
  void  setGains(float kp, float ki, float kd) { kp_ = kp; ki_ = ki; kd_ = kd; }
  void  setLimits(float uLim, float iZone)     { uLim_ = uLim; iZone_ = iZone; }
  void  reset()                                { integ_ = 0; }
  float update(float err, float rate, float dt);   // err = psi_dat - psi (deg), rate = deg/s
  float integral() const                       { return integ_; }
private:
  float kp_ = 0, ki_ = 0, kd_ = 0, uLim_ = 1, iZone_ = 1e9, integ_ = 0;
};
