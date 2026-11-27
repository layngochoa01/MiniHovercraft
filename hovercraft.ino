/*
 * HOVERCRAFT MINI - firmware chinh
 * ESP32 DevKit V1 (arduino-esp32 core 3.x) + MPU6050 + 4 dong co coreless qua MOSFET
 *
 * Cau truc:
 *   config.h     tham so (dien tu ket qua test)
 *   mpu6050.*    doc Gyro_Z theo datasheet
 *   motors.*     PWM 4 dong co, phan phoi vi sai
 *   pid.*        bo dieu khien PID Yaw
 *   control.*    may trang thai + vong 200 Hz (timer, core 1)
 *   web_ctrl.*   Wi-Fi + trang dieu khien dien thoai (core 0)
 *   logger.*     ghi du lieu, tai CSV
 *
 * Su dung: noi Wi-Fi "HOVERCRAFT" (12345678), mo http://192.168.4.1
 *   Xoay ngang dien thoai. ARM -> hieu chuan 2 s (giu xe yen) -> SAN SANG (dong co tat)
 *   -> kiem tra bao -> bam START -> quat nang tang dan -> CHAY
 *   Phim 4 huong: tren/duoi = ga, trai/phai = re. Nut DUNG = tat het ngay.
 *   Trang http://192.168.4.1/test : them bat/tat PID, chinh he so, ghi du lieu (cho nhom test)
 *   DISARM / mat ket noi: tat dong co day, giu quat nang 1 s roi ha dan.
 */
#include "config.h"
#include "motors.h"
#include "control.h"
#include "web_ctrl.h"
#include "tests.h"

void setup() {
  Serial.begin(9600);
  motors::begin();          
  motors::begin();          
#if TEST_MODE == 0
  web::begin();
  control::begin();
  Serial.printf("\nHovercraft san sang. Wi-Fi: %s  ->  http://192.168.4.1\n", WIFI_SSID);
#else
  tests::begin();
#endif
}

void loop() {
#if TEST_MODE == 0
  vTaskSuspend(nullptr);
#else
  tests::loop();
#endif
}
