#include "logger.h"
#include "config.h"

namespace {
  logger::Rec      buf[LOG_MAX];
  volatile size_t  n = 0;
  volatile bool    on = false;
}

namespace logger {
  void   start()  { n = 0; on = true; }
  void   stop()   { on = false; }
  bool   active() { return on; }
  void   push(const Rec &r) {
    if (!on) return;
    if (n >= LOG_MAX) { on = false; return; }   // day bo nho -> tu dung
    buf[n] = r; n = n + 1;
  }
  size_t     count()       { return n; }
  const Rec &at(size_t i)  { return buf[i]; }
}
