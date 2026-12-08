#pragma once
#include <chrono>
#include <algorithm>
namespace gtav {
struct StrictFramePacer {
  using Clock = std::chrono::steady_clock;
  Clock::time_point next{};
  int rate=0;
  Clock::time_point Deadline(Clock::time_point now,int fps) {
    if (fps <= 0 || rate != fps) { rate=fps; next=now; }
    return std::max(now,next);
  }
  void Complete(Clock::time_point now) {
    if (rate>0) next=now+std::chrono::nanoseconds((1000000000LL+rate-1)/rate);
  }
  void Reset() { rate=0; next={}; }
};
}
