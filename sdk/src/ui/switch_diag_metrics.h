#pragma once
#include <cstdint>
#include <algorithm>
namespace rex::switch_diag {
struct HeapSnapshot { uint64_t capacity=0, arena=0, used=0, free=0, untouched=0; bool valid=false; };
inline HeapSnapshot Heap(uint64_t capacity,uint64_t arena,uint64_t used,uint64_t free) {
 if(!capacity||arena>capacity||used>arena||free>arena-used)return {};
 return {capacity,arena,used,free,capacity-arena,true};
}
inline bool LowHeap(const HeapSnapshot& h) {
 return h.valid && h.free+h.untouched<=std::max<uint64_t>(64ull<<20,h.capacity/20);
}
struct Pressure {
 unsigned consecutive=0;bool alarmed=false;
 bool Update(const HeapSnapshot& h,bool contiguous) {
  if(!contiguous||!h.valid){consecutive=0;return false;}
  if(!LowHeap(h)){consecutive=0;alarmed=false;return false;}
  consecutive=std::min(consecutive+1,3u);
  if(consecutive==3&&!alarmed){alarmed=true;return true;}return false;
 }
};
inline bool CoreCountersConsistent(uint64_t total,uint64_t sum,unsigned valid) {
 if(valid!=4)return false;
 if(!total)return sum==0;
 const uint64_t tolerance=total/10+1;
 return sum>0&&(sum>total?sum-total:total-sum)<=tolerance;
}
}
