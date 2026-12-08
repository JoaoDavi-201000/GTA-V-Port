#pragma once
#include <algorithm>
#include <cmath>
#include <cstdint>
namespace gtav {
// Time is monotonic milliseconds. Only the actual guest loading state drives the clock.
// A wait is advisory to a guest polling state, never a sleep or a forced shutdown.
struct StoryLoadingGate {
  bool active=false;
  uint64_t start=0;
  void Observe(bool is_active,uint64_t now){
    if(is_active&&!active)start=now;
    active=is_active;
  }
  bool Wait(bool is_active,uint64_t now,double seconds){
    Observe(is_active,now);
    if(!active||!std::isfinite(seconds)||seconds<=0)return false;
    const auto minimum=uint64_t(std::clamp(seconds,0.0,120.0)*1000.0);
    return now>=start&&now-start<minimum;
  }
};
}
