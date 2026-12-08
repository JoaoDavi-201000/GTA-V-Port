// Minimal, deterministic, lossless RGB PNG encoder (stored DEFLATE blocks).
// For test captures only. No large compression workspace, no third-party dependency.
#pragma once
#include <array>
#include <cstdint>
#include <cstdio>
#include <cstddef>
#include <algorithm>
#include <memory>
#include <new>
#include <string_view>
namespace gtav::native {
inline constexpr auto DiagCrcTable() {
  std::array<uint32_t,256> a{};
  for(uint32_t i=0;i<256;i++){uint32_t c=i;for(unsigned j=0;j<8;j++)c=(c>>1)^((c&1)?0xedb88320u:0u);a[i]=c;}
  return a;
}
inline constexpr auto kDiagCrc=DiagCrcTable();
inline uint32_t DiagCrc(uint32_t c,const uint8_t* p,size_t n) {
  for(size_t i=0;i<n;i++)c=kDiagCrc[(c^p[i])&255]^(c>>8);
  return c;
}
inline bool DiagWrite(FILE* f,const void* p,size_t n){return std::fwrite(p,1,n,f)==n;}
inline bool DiagBE32(FILE* f,uint32_t v){uint8_t b[4]={uint8_t(v>>24),uint8_t(v>>16),uint8_t(v>>8),uint8_t(v)};return DiagWrite(f,b,4);}
inline bool DiagChunk(FILE* f,const char* type,const uint8_t* p,uint32_t n){
  uint32_t c=DiagCrc(~0u,reinterpret_cast<const uint8_t*>(type),4);
  c=DiagCrc(c,p,n);
  return DiagBE32(f,n)&&DiagWrite(f,type,4)&&(!n||DiagWrite(f,p,n))&&DiagBE32(f,~c);
}
inline bool WriteDiagPng(FILE* f,const uint8_t* rgba,uint32_t w,uint32_t h,size_t bytes,std::string_view meta={}){
  if(!f||!rgba||!w||!h||w>1920||h>1080||bytes!=uint64_t(w)*h*4)return false;
  const uint8_t sig[]={137,80,78,71,13,10,26,10};
  uint8_t hdr[13]={uint8_t(w>>24),uint8_t(w>>16),uint8_t(w>>8),uint8_t(w),
                   uint8_t(h>>24),uint8_t(h>>16),uint8_t(h>>8),uint8_t(h),8,2,0,0,0};
  if(!DiagWrite(f,sig,8)||!DiagChunk(f,"IHDR",hdr,13))return false;
  if(!meta.empty()){
    // Latin-1 ASCII metadata: keyword, NUL, value. Never include raw guest or personal data.
    if(meta.size()>512)return false;
    uint8_t chunk[521]={'C','a','p','t','u','r','e',0};
    std::copy(meta.begin(),meta.end(),chunk+8);
    if(!DiagChunk(f,"tEXt",chunk,uint32_t(meta.size()+8)))return false;
  }
  const uint32_t stride=w*3+1,raw=stride*h;
  // Each DEFLATE stored block contains whole scanlines; conversion is contiguous and vectorizable.
  const uint32_t rows_per_block=65535/stride,blocks=(h+rows_per_block-1)/rows_per_block;
  if(!DiagBE32(f,2+blocks*5+raw+4)||!DiagWrite(f,"IDAT",4))return false;
  uint32_t crc=DiagCrc(~0u,reinterpret_cast<const uint8_t*>("IDAT"),4);
  auto put=[&](const uint8_t* p,size_t n){crc=DiagCrc(crc,p,n);return DiagWrite(f,p,n);};
  const uint8_t zhdr[]={0x78,0x01};
  if(!put(zhdr,2))return false;
  std::unique_ptr<uint8_t[]> block(new(std::nothrow) uint8_t[65535]);
  if(!block)return false;
  uint32_t a=1,b=0;
  for(uint32_t y=0;y<h;){
    const uint32_t rows=std::min(rows_per_block,h-y),n=rows*stride;
    const uint16_t neg=uint16_t(~n);
    uint8_t dh[5]={uint8_t(y+rows==h),uint8_t(n),uint8_t(n>>8),uint8_t(neg),uint8_t(neg>>8)};
    for(uint32_t j=0;j<rows;j++){
      auto* dst=block.get()+j*stride;*dst++=0;
      auto* src=rgba+uint64_t(y+j)*w*4;
      for(uint32_t x=0;x<w;x++,src+=4,dst+=3){dst[0]=src[0];dst[1]=src[1];dst[2]=src[2];}
    }
    for(uint32_t i=0;i<n;){
      const uint32_t end=std::min(n,i+5552u);
      for(;i<end;i++){a+=block[i];b+=a;}a%=65521;b%=65521;
    }
    if(!put(dh,5)||!put(block.get(),n))return false;
    y+=rows;
  }
  const uint32_t adler=(b<<16)|a;
  uint8_t sum[4]={uint8_t(adler>>24),uint8_t(adler>>16),uint8_t(adler>>8),uint8_t(adler)};
  return put(sum,4)&&DiagBE32(f,~crc)&&DiagChunk(f,"IEND",nullptr,0)&&std::fflush(f)==0;
}
}
