// Exact initialization of the per-draw shared texture slot block.
#pragma once
#include <algorithm>
#include <cstdint>
namespace gtav::native {
inline void InitSlotDefaults(uint32_t* sc,uint32_t null2d,uint32_t null3d,uint32_t nullcube,uint32_t sampler){
  std::fill_n(sc,32,null2d);
  std::fill_n(sc+32,32,null3d);
  std::fill_n(sc+64,32,nullcube);
  std::fill_n(sc+96,32,sampler);
  std::fill_n(sc+160,32,0x3F800000u);
}
}
