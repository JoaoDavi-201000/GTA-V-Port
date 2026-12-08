#pragma once
#include <bit>
#include <compare>
#include <cstdint>
#include <cstddef>
#include <initializer_list>
namespace gtav::native {
// Hashes are lookup hints, not resource identity. All fields participate in equality.
// Distinguish a packed depth/stencil image from a normal color resolve.
struct ResolveIdentity {
  uint32_t address, format, width, height, mips, layers, scale_bits, kind;
  auto operator<=>(const ResolveIdentity&) const = default;
  static ResolveIdentity Make(uint32_t a,uint32_t f,uint32_t w,uint32_t h,
                              uint32_t m,uint32_t l,float scale,uint32_t k) {
    return {a,f,w,h,m,l,std::bit_cast<uint32_t>(scale),k};
  }
};
struct ResolveIdentityHash {
  size_t operator()(const ResolveIdentity& k) const noexcept {
    uint64_t h=14695981039346656037ull;
    for (uint32_t v : {k.address,k.format,k.width,k.height,k.mips,k.layers,k.scale_bits,k.kind}) {
      h^=v; h*=1099511628211ull;
    }
    return size_t(h^(h>>32));
  }
};
}
