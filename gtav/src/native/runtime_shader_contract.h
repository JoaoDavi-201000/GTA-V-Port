#pragma once
#include <algorithm>
#include <charconv>
#include <cstdint>
#include <string_view>
#include <vector>
namespace gtav::native {
// Startup selection: empty/"none", "all", or comma/space separated 16-digit shader hashes.
// No arbitrary executable code is loaded by this contract.
struct ShaderInputSelection {
 bool all=false, valid=true;
 std::vector<uint64_t> hashes;
 static ShaderInputSelection Parse(std::string_view s) {
  ShaderInputSelection r;
  if(s=="all"){r.all=true;return r;}
  if(s.empty()||s=="none")return r;
  while(!s.empty()){
   auto i=s.find_first_not_of(" ,\t");
   if(i==s.npos)break;
   s.remove_prefix(i);
   auto j=s.find_first_of(" ,\t");
   auto token=s.substr(0,j);
   uint64_t h=0;
   auto f=std::from_chars(token.data(),token.data()+token.size(),h,16);
   if(token.size()!=16||f.ec!=std::errc{}||f.ptr!=token.data()+token.size()||!h||r.hashes.size()>=4096){
    r.valid=false;r.hashes.clear();return r;
   }
   r.hashes.push_back(h);
   if(j==s.npos)break;
   s.remove_prefix(j);
  }
  std::sort(r.hashes.begin(),r.hashes.end());
  r.hashes.erase(std::unique(r.hashes.begin(),r.hashes.end()),r.hashes.end());
  return r;
 }
 bool Has(uint64_t h) const {
  return valid&&h&&(all||std::binary_search(hashes.begin(),hashes.end(),h));
 }
};
inline bool FetchMaskCovers(uint32_t previous,uint32_t current){return (previous&current)==current;}
// An offset alone does not identify initialized data. Runs must cover every new read.
template<class Runs> bool ConstantRunsCover(const Runs& previous,const Runs& current){
 for(auto c:current){
  uint32_t at=c.first,end=at+c.count;
  for(auto p:previous){
   if(p.first>at)break;
   if(uint32_t(p.first)+p.count>at)at=uint32_t(p.first)+p.count;
   if(at>=end)break;
  }
  if(at<end)return false;
 }
 return true;
}
// Check actual attribute extent rather than assuming that an attribute cannot
// cross one vertex stride. Keep the complete bulk-copy span inside guest memory.
inline bool StreamReadBytes(uint32_t stride,uint32_t vertices,uint32_t max_end,uint64_t available,
                            bool strict,uint64_t& bytes){
 if(!stride||!vertices||!max_end||(strict&&max_end>stride))return false;
 bytes=std::max(uint64_t(vertices)*stride,uint64_t(vertices-1)*stride+max_end);
 return bytes<=available;
}
}
