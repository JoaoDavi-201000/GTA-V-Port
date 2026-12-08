#pragma once
#include <algorithm>
#include <cmath>
#include <cstdint>
namespace gtav::native {
inline uint32_t ViewportRows(float x,float y,float w,float h,float z0,float z1,uint32_t cap){
  for(float v:{x,y,w,h,z0,z1})if(!std::isfinite(v)||std::fabs(v)>1048576.0f)return 0;
  if(w<=0||h==0||!cap)return 0;
  // Preserve the original conservative allocation extent, including Y-flipped viewports.
  return uint32_t(std::clamp(std::max(double(y),double(y)+std::fabs(double(h)))+1.0,1.0,double(cap)));
}
}
