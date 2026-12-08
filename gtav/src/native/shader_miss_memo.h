// GTA V-Port 0.0.1 - generation-scoped negative shader lookup memo.
// Contributions: JJ (João). A miss is valid only while the compiler generation is unchanged.
// Render-thread-owned. Collisions replace the entry; no stale hit for another shader key.
#pragma once
#include <array>
#include <cstdint>
#include <cstddef>
namespace gtav::native {
class ShaderMissMemo {
 public:
  bool Contains(uint64_t key, uint64_t generation) const {
    const auto& e = entries_[Slot(key)];
    return e.valid && e.key == key && e.generation == generation;
  }
  void Remember(uint64_t key, uint64_t generation) {
    entries_[Slot(key)] = {key, generation, true};
  }
 private:
  static constexpr size_t kEntries = 64;
  static size_t Slot(uint64_t key) { return (key ^ (key >> 29)) & (kEntries - 1); }
  struct Entry { uint64_t key = 0, generation = 0; bool valid = false; };
  std::array<Entry, kEntries> entries_{};
};
}
