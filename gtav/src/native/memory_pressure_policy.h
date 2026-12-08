#pragma once
#include <cstdint>
namespace gtav::native {
// All values are bytes. Unknown aggregate samples cannot clear a latched warning.
// The uncommitted heap is a separate signal, not a measurement of the largest malloc chunk.
struct MemoryPressurePolicy {
  bool active=false;
  bool Update(int32_t floor_mb,uint64_t available,uint64_t uncommitted,bool emergency){
    constexpr uint64_t M=1ull<<20;
    if(floor_mb<=0){active=false;return active;}
    const uint64_t floor=uint64_t(floor_mb)*M;
    const bool known=available!=UINT64_MAX, room_known=uncommitted!=UINT64_MAX;
    if(emergency||(known&&available<=floor+300*M)||(room_known&&uncommitted<128*M)){
      active=true;
    }else if(known&&available>=floor+500*M&&(!room_known||uncommitted>=256*M)){
      active=false;
    }
    return active;
  }
};
}
