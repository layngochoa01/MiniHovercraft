#include "mpu6050.h"
#include "config.h"
#include <Wire.h>

namespace {
  constexpr uint8_t REG_SMPLRT_DIV = 0x19, REG_CONFIG = 0x1A, REG_GYRO_CONFIG = 0x1B, REG_ACCEL_CONFIG = 0x1C;
  constexpr uint8_t REG_GYRO_ZOUT_H = 0x47, REG_SIG_PATH_RST = 0x68, REG_PWR_MGMT_1 = 0x6B, REG_WHO_AM_I = 0x75;
  const float FS_LSB[4] = {131.0f, 65.5f, 32.8f, 16.4f};
  float lsb = 65.5f;

  bool wr(uint8_t reg, uint8_t val) {
    Wire.beginTransmission(MPU_ADDR); Wire.write(reg); Wire.write(val);
    return Wire.endTransmission() == 0;
  }
  bool rd(uint8_t reg, uint8_t *buf, uint8_t n) {
    Wire.beginTransmission(MPU_ADDR); Wire.write(reg);
    if (Wire.endTransmission(false) != 0) return false;
    if (Wire.requestFrom(MPU_ADDR, n) != n) return false;
    for (uint8_t i = 0; i < n; i++) buf[i] = Wire.read();
    return true;
  }
  bool wrVerify(uint8_t reg, uint8_t val) {
    uint8_t back = 0xFF;
    return wr(reg, val) && rd(reg, &back, 1) && back == val;
  }
}

namespace mpu {
  void begin() { Wire.begin(PIN_SDA, PIN_SCL); Wire.setClock(400000); }
  bool whoAmIOk() { uint8_t v = 0; return rd(REG_WHO_AM_I, &v, 1) && v == 0x68; }
  void reset() { wr(REG_PWR_MGMT_1, 0x80); }
  void signalPathReset() { wr(REG_SIG_PATH_RST, 0x07); }

  bool configure(uint8_t dlpf, uint8_t fs) {
    dlpf &= 0x07; fs &= 0x03;
    bool ok = true;
    ok &= wrVerify(REG_PWR_MGMT_1,  0x01);                 // thoat SLEEP, clock PLL gyro X
    ok &= wrVerify(REG_SMPLRT_DIV,  dlpf == 0 ? 7 : 0);    // luon 1 kHz
    ok &= wrVerify(REG_CONFIG,      dlpf);                 // bat DLPF phan cung
    ok &= wrVerify(REG_GYRO_CONFIG, fs << 3);
    ok &= wrVerify(REG_ACCEL_CONFIG, 0x00);
    lsb = FS_LSB[fs];
    return ok;
  }

  bool readGzRaw(int16_t &raw) {
    uint8_t b[2];
    if (!rd(REG_GYRO_ZOUT_H, b, 2)) return false;
    raw = (int16_t)((b[0] << 8) | b[1]);
    return true;
  }

  float lsbPerDps() { return lsb; }
}
