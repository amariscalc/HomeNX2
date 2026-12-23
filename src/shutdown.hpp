#pragma once
#include <cstdint>
// hbmenu also interprets Plus as exit. Hand back a stable neutral input.
struct ReleaseGate {
  uint32_t idleSince = 0;
  bool idle = false;
  bool update(bool held, uint32_t now) {
    if (held) {
      idle = false;
      return false;
    }
    if (!idle) {
      idle = true;
      idleSince = now;
    }
    return now - idleSince >= 100;
  }
};
