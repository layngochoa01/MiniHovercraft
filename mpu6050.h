// mpu6050.h - doc Gyro_Z theo datasheet (Register Map rev 4.2), khong delay
#pragma once
#include <Arduino.h>

namespace mpu {
  void  begin();                              // I2C 400 kHz
  bool  whoAmIOk();                           // WHO_AM_I == 0x68
  void  reset();                              // DEVICE_RESET (can cho 100 ms)
  void  signalPathReset();                    // reset duong tin hieu (can cho 100 ms)
  bool  configure(uint8_t dlpf, uint8_t fs);  // ghi + doc lai kiem tra
  bool  readGzRaw(int16_t &raw);
  float lsbPerDps();
}
