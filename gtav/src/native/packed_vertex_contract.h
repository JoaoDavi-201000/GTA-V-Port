#pragma once
#include <algorithm>
#include <charconv>
#include <cstdint>
#include <cstring>
#include <string_view>
namespace gtav::native {
// Packed GLSL metadata: vin describes the original locations consumed as hardware vertex
// attributes. Indirect-fetch records are a different address space and are not vertex attributes.
struct PackedVertexContract {
 uint32_t inputs=~0u,raw=~0u;
 bool valid=false,raw_explicit=false;
};
inline PackedVertexContract ParsePackedVertexContract(const uint8_t* data,size_t size){
 PackedVertexContract c;
 if(!data||size<16||std::memcmp(data,"BDK3",4))return c;
 auto le=[](const uint8_t* p){return uint32_t(p[0])|uint32_t(p[1])<<8|uint32_t(p[2])<<16|uint32_t(p[3])<<24;};
 uint32_t gl=le(data+8),dk=le(data+12);
 if(le(data+4)!=0||!gl||uint64_t(gl)+dk+16!=size)return c;
 std::string_view s(reinterpret_cast<const char*>(data+16),gl);
 auto i=s.find("// banjo-dk ");
 if(i==s.npos||i>256)return c;
 auto line=s.substr(i,s.find('\n',i)-i);
 auto field=[&](std::string_view k){auto pos=line.find(k);if(pos==line.npos)return std::string_view{};auto v=line.substr(pos+k.size());return v.substr(0,v.find(' '));};
 // Missing metadata is conservative. Explicit vin= is valid for a shader with
 // no conventional attributes (the driver also uses an empty input vector).
 if(line.find(" vin=")==line.npos)return c;
 auto vin=field(" vin=");
 if(vin.empty()){
  auto prefix=s.substr(0,s.find("void main"));
  while(!prefix.empty()){
   auto at=prefix.find('\n');auto decl=prefix.substr(0,at);
   if(decl.find("layout(location")!=decl.npos&&decl.find(" in ")!=decl.npos)return c;
   if(at==prefix.npos)break;
   prefix.remove_prefix(at+1);
  }
 }
 uint32_t mask=0,count=0;
 while(!vin.empty()){
  auto pos=vin.find(',');auto t=vin.substr(0,pos);uint32_t v=0;
  auto r=std::from_chars(t.data(),t.data()+t.size(),v,10);
  if(t.empty()||r.ec!=std::errc{}||r.ptr!=t.data()+t.size()||v>=32||count>=16||(mask&(1u<<v)))return c;
  mask|=1u<<v;++count;
  if(pos==vin.npos)break;
  vin.remove_prefix(pos+1);if(vin.empty())return c;
 }
 c.inputs=mask;c.valid=true;
 auto raw=field(" gtav_raw=");
 if(!raw.empty()){
  uint32_t m=0;auto r=std::from_chars(raw.data(),raw.data()+raw.size(),m,16);
  if(raw.size()==8&&r.ec==std::errc{}&&r.ptr==raw.data()+raw.size()){c.raw=m;c.raw_explicit=true;}
 }
 return c;
}
inline uint32_t RequiredStreamMask(uint32_t input_mask,const uint32_t* loc,const uint32_t* slots,size_t n){
 uint32_t mask=0;
 for(size_t i=0;i<n;i++)if(loc[i]<32&&slots[i]<32&&(input_mask&(1u<<loc[i])))mask|=1u<<slots[i];
 return mask;
}
inline bool RawFetchWordsFit(uint32_t index,uint32_t stride,uint32_t offset,uint32_t words,uint32_t bytes){
 const uint32_t n=bytes/4;
 return words&&offset<=n&&words<=n-offset&&(!stride||index<=(n-offset-words)/stride);
}
}
