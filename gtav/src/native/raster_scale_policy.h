#pragma once
#include <cmath>
#include <algorithm>
#include <cstdint>
namespace gtav::native {
inline float NormalizeRasterOverride(double v) {
  return std::isfinite(v)&&v>0.0?float(std::clamp(v,0.35,1.0)):0.0f;
}
// A stable pitch group policy, not a per-pass guess: EDRAM targets are reused.
// 320/640 stay native in coherent mode to preserve the learned MSAA water alias path.
inline float ChooseRasterScale(float scene,uint32_t color_pitch,uint32_t depth_pitch,bool depth,
                               uint32_t pitch,uint32_t msaa,bool coherent,float group160,float group560) {
  if(msaa)return 1.0f;
  if(pitch==160&&group160>0)return group160;
  if(pitch==560&&group560>0)return group560;
  if(pitch>=1280)return scene;
  if(coherent) {
    if(pitch==320||pitch==640)return 1.0f;
    return pitch>=color_pitch&&pitch==depth_pitch?scene:1.0f;
  }
  return (depth?pitch==depth_pitch:pitch>=color_pitch)?scene:1.0f;
}
}
