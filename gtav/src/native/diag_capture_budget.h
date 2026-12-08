#pragma once
#include <cstdint>
namespace gtav::native {
// Admit a manual capture only when the previous screenshot has finished and the
// minimum interval elapsed. A denied edge cannot enqueue or supersede an active report.
class ManualCaptureBudget {
 public:
  bool Admit(uint64_t tick,uint64_t freq,bool busy,uint32_t interval_ms) {
    if(!freq||busy)return false;
    const uint64_t ms=interval_ms;
    const uint64_t wait=(freq/1000)*ms+(freq%1000)*ms/1000;
    if(seen_ && (tick<last_||tick-last_<wait))return false;
    last_=tick;seen_=true;return true;
  }
 private:
  uint64_t last_=0;
  bool seen_=false;
};
}
