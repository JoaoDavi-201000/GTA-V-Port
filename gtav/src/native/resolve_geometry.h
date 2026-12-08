#pragma once
#include <algorithm>
#include <cstdint>
#include <cmath>
#include <limits>
namespace gtav::native {
// The guest uses unsigned coordinates; clipping must not overflow or turn an
// empty region into a whole-surface copy.
struct ResolveAxis { uint32_t first=0,last=0,dest=0; };
inline ResolveAxis ClipResolveAxis(uint32_t first,uint32_t last,uint32_t dest,
                                  uint32_t src_extent,uint32_t dst_extent){
 const uint32_t end=std::min(last,src_extent);
 if(first>=end||dest>=dst_extent)return {first,first,dest};
 return {first,first+std::min(end-first,dst_extent-dest),dest};
}
struct HostResolveAxis { int32_t first=0,last=0,dest=0; };
inline HostResolveAxis ScaleResolveAxis(ResolveAxis a,float scale,uint32_t src_extent,uint32_t dst_extent){
 if(!std::isfinite(scale)||scale<=0||a.first>=a.last)return {};
 auto round=[&](uint32_t v)->int64_t{
  const float x=float(v)*scale;
  return std::isfinite(x)&&double(x)<=INT32_MAX?std::lround(x):INT64_MAX;
 };
 const int64_t f=round(a.first),e=round(a.last),p=round(a.dest);
 if(f<0||p<0||f>=src_extent||p>=dst_extent||e<=f||e>INT32_MAX||p>INT32_MAX)return {};
 const int64_t n=std::min({e-f,int64_t(src_extent)-f,int64_t(dst_extent)-p});
 return {int32_t(f),int32_t(f+std::max<int64_t>(n,0)),int32_t(p)};
}
// The two halves can be observed in either order. Only matching edges of the
// same guest surface count; a full resolve is not a top-half observation.
struct TileCoverage {
 uint32_t top_end=0,bottom_start=0;
 void Note(uint32_t y1,uint32_t y2,uint32_t py,uint32_t height){
  if(y1>=y2||y2>height||py!=y1)return;
  if(y1==0){if(y2<height)top_end=y2;else {top_end=0;bottom_start=0;}}
  else if(y1%16==0)bottom_start=y1;
 }
 bool TopOnly(uint32_t split) const {return split&&top_end==split&&!bottom_start;}
 bool Bottom(uint32_t split) const {return split&&bottom_start==split;}
};
inline bool TileAliasBase(uint32_t base,uint32_t pitch,uint32_t split,uint32_t& other){
 if(!pitch||!split||split%16)return false;
 const uint64_t value=uint64_t(base)+uint64_t(split/16)*((uint64_t(pitch)+79)/80);
 if(value>=0x1000)return false;
 other=uint32_t(value);return true;
}
}
