#pragma once
#include <cstdint>
namespace gtav::native {
struct StencilRegister {
 uint8_t reference,read_mask,write_mask;
};
constexpr StencilRegister DecodeStencilRegister(uint32_t word){
 return {uint8_t(word),uint8_t(word>>8),uint8_t(word>>16)};
}
constexpr StencilRegister KeepLightVolumeBits(StencilRegister v,bool enabled){
 if(enabled&&v.write_mask==0xff&&(v.reference&~0x60u)==0&&
    (v.read_mask&~0x60u)==0&&v.reference)v.write_mask=0x60;
 return v;
}
struct StencilRegisters {StencilRegister front,back;};
constexpr StencilRegisters SelectStencilRegisters(uint32_t front,uint32_t back,
                                                  bool two_sided,bool rect,bool keep_light_bits){
 const auto f=KeepLightVolumeBits(DecodeStencilRegister(front),keep_light_bits);
 const auto b=two_sided&&!rect?KeepLightVolumeBits(DecodeStencilRegister(back),keep_light_bits):f;
 return {f,b};
}
}
