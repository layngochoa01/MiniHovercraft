// =====================================================================
//  config.h - TOAN BO THAM SO CUA HE THONG
//  Gia tri danh dau [TEST x] se duoc thay bang so lieu do duoc o test tuong ung.
// =====================================================================
#pragma once
#include <Arduino.h>

#define TEST_MODE 4
constexpr int PIN_LED = 2;       // LED xanh tren board DevKit V1
// ---------- Chan ket noi (theo schematic) ----------
constexpr int PIN_SDA    = 21;
constexpr int PIN_SCL    = 22;
constexpr int PIN_LIFT1  = 27;   // M1 - quat nang 1
constexpr int PIN_LIFT2  = 26;   // M2 - quat nang 2
constexpr int PIN_THR_L  = 32;   // M3 - day trai
constexpr int PIN_THR_R  = 33;   // M4 - day phai

// ---------- PWM (ESP32 LEDC: tan so x 2^bit <= 80 MHz) ----------
constexpr uint32_t PWM_FREQ_HZ  = 20000;   // [TEST P2] chon tan so it rit, MOSFET mat
constexpr uint8_t  PWM_RES_BITS = 10;      // 0..1023

// ---------- Vong dieu khien ----------
constexpr uint32_t CTRL_HZ = 200;          // [TEST P4] chu ky nho nhat chay kip khi co Wi-Fi
constexpr float    CTRL_DT = 1.0f / CTRL_HZ;

// ---------- MPU6050 (datasheet) ----------
constexpr uint8_t  MPU_ADDR      = 0x68;   // AD0 = GND
constexpr uint8_t  MPU_DLPF_CFG  = 3;      // [TEST P1] 42 Hz, tre 4.8 ms
constexpr uint8_t  MPU_FS_SEL    = 1;      // +-500 deg/s -> 65.5 LSB/(deg/s)
constexpr float    GYRO_SIGN     = +1.0f;  // [TEST P1 - dau gyro] -1 neu xoay phai ma psi giam
constexpr uint32_t CALIB_MS      = 2000;   // [TEST P1] thoi gian hieu chuan bias
constexpr float    CALIB_MAX_STD = 0.5f;   // deg/s: nhieu hon -> xe dang bi dong, hieu chuan lai

// ---------- Quat nang ----------
constexpr float    LIFT_DUTY     = 0.70f;  // [TEST P2] quat nang co dinh 70% (tam test)
constexpr float    LIFT_TRIM1    = 0.00f;  // [TEST P2] bu lech quat 1
constexpr float    LIFT_TRIM2    = 0.00f;  // [TEST P2] bu lech quat 2
constexpr uint32_t LIFT_RAMP_MS  = 1000;   // tang dan quat nang cho xe noi em
constexpr uint32_t LIFT_HOLD_MS  = 1000;   // dung binh thuong: giu quat nang cho xe truot cham lai
constexpr uint32_t LIFT_DOWN_MS  = 500;    // roi giam dan quat nang cho xe ha em

// ---------- Dong co day ----------
constexpr float THR_DEADBAND = 0.10f;      // [TEST P2] duty bat dau quay
constexpr float BASE_MAX     = 0.50f;      // [TEST P2] ga tien toi da
constexpr float U_LIM        = 0.30f;      // [TEST P2] chenh lech toi da giua 2 dong co day

// ---------- Lai ----------
constexpr float YAW_RATE_MAX = 90.0f;      // deg/s: keo het thanh lai -> huong dat quay 90 deg/s
constexpr float MAX_ERR_DEG  = 60.0f;      // gioi han sai so de huong dat khong chay qua xa

// ---------- PID (don vi: u tren 1 do) ----------
constexpr float KP_DEFAULT = 0.010f;       // [TEST P4] tu nhan dang he thong
constexpr float KI_DEFAULT = 0.010f;
constexpr float KD_DEFAULT = 0.004f;
constexpr float I_ZONE_DEG = 10.0f;        // chi tich phan khi |e| < 10 do (chong bao hoa)

// ---------- Failsafe ----------
constexpr uint32_t FAILSAFE_MS = 400;      // [TEST P3] mat lenh lau hon -> tat dong co

// ---------- Wi-Fi ----------
constexpr const char *WIFI_SSID = "HOVERCRAFT";
constexpr const char *WIFI_PASS = "12345678";

// ---------- Ghi du lieu ----------
constexpr uint32_t LOG_HZ      = 50;
constexpr uint32_t LOG_SECONDS = 30;
constexpr uint32_t LOG_MAX     = LOG_HZ * LOG_SECONDS;
