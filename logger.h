// logger.h - ghi du lieu vao RAM de tai ve dang CSV (phuc vu kiem chung, bao cao)
#pragma once
#include <Arduino.h>

namespace logger {
  struct Rec { uint32_t ms; float psi, psiSet, rate, u; uint16_t dL, dR; };
  void       start();
  void       stop();
  bool       active();
  void       push(const Rec &r);     // goi tu task dieu khien
  size_t     count();
  const Rec &at(size_t i);
}
