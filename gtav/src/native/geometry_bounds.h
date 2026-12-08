#pragma once
#include <cstdint>
#include <cstddef>
#include <limits>
#include <algorithm>
namespace gtav::native {
// All calculations use widened integers, never wrap a guest index into vertex zero.
inline bool IndexSliceFits(uint32_t start,uint32_t count,uint32_t unit,uint64_t bytes) {
  return (unit==2||unit==4)&&count&&uint64_t(start)+count<=bytes/unit;
}
inline bool VertexSliceFits(uint32_t start,uint32_t count,uint32_t vertices) {
  return count&&uint64_t(start)+count<=vertices;
}
inline bool RebasedVertex(uint32_t index,int32_t base,uint32_t snap_first,uint32_t vertices,uint32_t* result=nullptr) {
  const int64_t v=int64_t(index)+base-int64_t(snap_first);
  if(v<0||uint64_t(v)>=vertices)return false;
  if(result)*result=uint32_t(v);
  return true;
}
inline bool ReadIndexBE(const uint8_t* data,uint64_t bytes,uint32_t start,uint32_t i,uint32_t unit,uint32_t& out) {
  if(!data||!IndexSliceFits(start,i==UINT32_MAX?0:i+1,unit,bytes))return false;
  const uint64_t offset=(uint64_t(start)+i)*unit;
  const auto* p=data+offset;
  out=unit==4?(uint32_t(p[0])<<24|uint32_t(p[1])<<16|uint32_t(p[2])<<8|p[3]):uint32_t(p[0])<<8|p[1];
  return true;
}
inline bool PhysicalSpanFits(uint32_t address,uint64_t bytes) {
  return bytes>0&&bytes<=0x20000000ull-(address&0x1fffffffu);
}
inline bool StripCut(uint32_t primitive,uint32_t index,uint32_t unit) {
  return (primitive==3||primitive==6)&&index==(unit==2?0xffffu:0xffffffffu);
}
inline bool IndexedVertexRange(const uint8_t* data,uint64_t bytes,uint32_t start,uint32_t count,uint32_t unit,
                               uint32_t primitive,int32_t base,uint64_t& first,uint64_t& last) {
  if(!data||!IndexSliceFits(start,count,unit,bytes))return false;
  first=UINT64_MAX;last=0;
  for(uint32_t i=0;i<count;i++){
    uint32_t v=0;
    if(!ReadIndexBE(data,bytes,start,i,unit,v))return false;
    if(StripCut(primitive,v,unit))continue;
    const int64_t adjusted=int64_t(v)+base;
    if(adjusted<0||adjusted>=UINT32_MAX)return false;
    first=std::min(first,uint64_t(adjusted));last=std::max(last,uint64_t(adjusted)+1);
  }
  return first<last;
}
// Validate the exact little-endian bytes that will be submitted to the GPU,
// not a live source that may have changed since an earlier sampled hash.
inline bool HostIndexSliceValid(const uint8_t* data,uint64_t bytes,uint32_t count,uint32_t unit,
                               uint32_t primitive,int32_t base,uint32_t first,uint32_t limit){
 if(!data||!IndexSliceFits(0,count,unit,bytes))return false;
 bool seen=false;
 for(uint32_t i=0;i<count;++i){
  const auto* p=data+uint64_t(i)*unit;
  uint32_t v=uint32_t(p[0])|(uint32_t(p[1])<<8);
  if(unit==4)v|=uint32_t(p[2])<<16|uint32_t(p[3])<<24;
  if(StripCut(primitive,v,unit))continue;
  if(!RebasedVertex(v,base,first,limit))return false;
  seen=true;
 }
 return seen;
}
inline bool ExpandedIndexCount(uint32_t primitive,uint32_t count,uint32_t& result) {
  uint64_t n=primitive==13?uint64_t(count/4)*6:primitive==5&&count>=3?uint64_t(count-2)*3:0;
  if(!n||n>UINT32_MAX/4)return false;
  result=uint32_t(n);return true;
}
inline bool VertexByteSpan(uint32_t offset,uint32_t stride,uint32_t vertices,uint32_t elem_offset,uint32_t elem_bytes,uint64_t bytes) {
  if(!stride||!vertices||!elem_bytes||uint64_t(elem_offset)+elem_bytes>stride||offset>bytes)return false;
  return uint64_t(vertices-1)*stride+elem_offset+elem_bytes<=bytes-offset;
}
}
