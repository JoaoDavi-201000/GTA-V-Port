#pragma once
#include <cstdint>
#include <cmath>
namespace gtav::native {
enum class MapClass : uint32_t {None,Sun,Local,Reflection};
inline MapClass ClassifyMap(uint8_t dl,float viewport_width,uint32_t w,uint32_t h,bool whole,bool simple,bool front) {
  if (!whole||!simple||front||!w||!h||w>2048||h>2048||!std::isfinite(viewport_width)) return MapClass::None;
  if(dl==0x0A) return MapClass::Reflection;
  if(dl==0x0C && std::fabs(viewport_width-640.0f)<0.01f) return MapClass::Sun;
  if(dl==0x0C && viewport_width>0 && viewport_width<=256.0f) return MapClass::Local;
  return MapClass::None;
}
inline uint32_t MapSampleDivisor(int requested,uint32_t width,uint32_t height) {
  if ((requested!=2&&requested!=4)||width<64||height<64||
      width%uint32_t(requested)||height%uint32_t(requested)) return 1;
  return uint32_t(requested);
}
}
