// motors.h - 4 kenh PWM qua MOSFET low-side
#pragma once
#include <Arduino.h>

namespace motors {
  void  begin();                          // tat ca = 0 ngay khi khoi dong
  void  setLift(float duty);              // 0..1, co cong trim tung quat
  void  setThrust(float left, float right); // 0..1, co bu vung chet
  void  stopThrust();
  void  stopAll();
  float dutyL();
  float dutyR();
  float dutyLift();
  void  setRaw(int pin, float duty);      
  }
