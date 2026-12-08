#pragma once
// Exact read-only byte-range cache. External mutex owns all operations; returned shared
// buffers remain valid after unlock/eviction. Full key equality, never hash-only identity.
#include <cstddef>
#include <cstdint>
#include <list>
#include <memory>
#include <unordered_map>
#include <vector>
#include <utility>

namespace rex::filesystem {
class ExactRangeCache {
 public:
  struct Key {
    uint32_t file;
    uint64_t offset;
    uint32_t length;
    bool operator==(const Key&) const = default;
  };
  using Data=std::shared_ptr<const std::vector<uint8_t>>;
 private:
  struct Hash {
    size_t operator()(const Key& k) const noexcept {
      uint64_t h=k.offset ^ (uint64_t(k.file)<<32) ^ uint64_t(k.length);
      h^=h>>30; h*=UINT64_C(0xbf58476d1ce4e5b9);
      h^=h>>27; h*=UINT64_C(0x94d049bb133111eb);
      return size_t(h^(h>>31));
    }
  };
  struct Entry { Key key; Data data; };
  using Queue=std::list<Entry>;
  Queue lru_;
  std::unordered_map<Key,Queue::iterator,Hash> index_;
  size_t bytes_=0;
 public:
  ExactRangeCache()=default;
  ExactRangeCache(const ExactRangeCache&)=delete;
  ExactRangeCache& operator=(const ExactRangeCache&)=delete;
  size_t size() const noexcept { return index_.size(); }
  size_t bytes() const noexcept { return bytes_; }
  void Clear() noexcept { index_.clear(); lru_.clear(); bytes_=0; }
  size_t Trim(size_t byte_cap,size_t entry_cap) noexcept {
    size_t evicted=0;
    while (!lru_.empty() && (bytes_>byte_cap || size()>entry_cap)) {
      const auto& e=lru_.back();
      bytes_-=e.data->size();
      index_.erase(e.key);
      lru_.pop_back();
      ++evicted;
    }
    return evicted;
  }
  Data Find(Key key) {
    auto it=index_.find(key);
    if (it==index_.end()) return {};
    lru_.splice(lru_.begin(),lru_,it->second);
    return it->second->data;
  }
  // The cap includes payload bytes; entry_cap bounds index/list overhead. A caller holding
  // an evicted shared_ptr can temporarily extend actual residency beyond the cache cap.
  size_t Insert(Key key,Data data,size_t byte_cap,size_t entry_cap) {
    size_t evicted=Trim(byte_cap,entry_cap);
    if (!key.file || !key.length || !data || data->empty() || data->size()>key.length ||
        data->size()>byte_cap || !entry_cap) return evicted;
    if (Find(key)) return evicted;
    // Remove old entries before adding, so payload accounting cannot overflow.
    evicted+=Trim(byte_cap-data->size(),entry_cap-1);
    lru_.push_front({key,std::move(data)});
    try {
      auto [it,ok]=index_.emplace(key,lru_.begin());
      if (!ok) { lru_.pop_front(); return evicted; }
    } catch (...) { lru_.pop_front(); throw; }
    bytes_+=lru_.front().data->size();
    return evicted;
  }
};
} // namespace rex::filesystem

