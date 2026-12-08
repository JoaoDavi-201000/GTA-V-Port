#pragma once
#include <algorithm>
#include <cstdint>

namespace gtav::native {
enum class HoldAction { Live, Repeat, Capture };
struct HoldFramePolicy {
  bool valid = false, spent = false;
  uint32_t run = 0;
  HoldAction Decide(bool enabled, bool same_shape, bool transient, bool incomplete, uint32_t limit) {
    if (!enabled) { *this = {}; return HoldAction::Live; }
    if (!same_shape) valid = false;
    if (!incomplete) { spent = false; run = 0; return HoldAction::Capture; }
    if (transient && valid && !spent && run >= std::max(1u, limit)) spent = true;
    if (transient && valid && !spent) { ++run; return HoldAction::Repeat; }
    return HoldAction::Live;
  }
  void MarkCaptured() { valid = true; }
};
}  // namespace gtav::native
