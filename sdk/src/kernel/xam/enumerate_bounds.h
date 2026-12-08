#pragma once
#include <cstdint>
namespace rex::kernel::xam {
// The guest's XamEnumerate wrapper masks bit 0x20 before rejecting flags.
inline constexpr bool EnumerateFlagsValid(uint32_t flags) noexcept {
 return (flags & ~uint32_t{0x20}) == 0;
}
inline bool EnumerateFits(uint64_t bytes,uint64_t stride,uint64_t count){
 return stride&&count&&count<=bytes/stride;
}
}
