// gtav - one guest frame as recorded for the native renderer.
//
// Guest threads append commands between two Swaps; the render thread replays them. Bulky
// per-command state (register shadow, constants, index data) lives in the packet's byte arena
// and is referenced by offset. Switch packets retain segmented storage; other hosts retain
// the original contiguous storage.

#pragma once

#include "geometry_bounds.h"
#include <atomic>
#include <algorithm>
#include <cstdint>
#include <cstring>
#include <cstdio>
#include <limits>
#include <memory>
#include <new>
#include <vector>
#include <utility>

namespace gtav::native {

// Copied verbatim from the D3D device at draw time (offsets in d3d_map.h).
constexpr uint32_t kRegShadowBegin = 10112;  // bool/loop constants, then register blocks
constexpr uint32_t kRegShadowEnd = 11008;
constexpr uint32_t kRegShadowSize = kRegShadowEnd - kRegShadowBegin;
constexpr uint32_t kFetchSize = 32 * 6 * 4;
constexpr uint32_t kAluSize = 256 * 16;
constexpr uint32_t kMaxVertexElements = 16;
constexpr uint32_t kMaxStreams = 4;
constexpr uint32_t kWritebackMaxTexels = 128 * 128;
constexpr uint32_t kWritebackPage = 4096;

struct VertexElement {  // D3DVERTEXELEMENT9 as the XDK stores it (host-endian copy)
  uint16_t stream, offset;
  uint32_t type;
  uint8_t method, usage, usage_index, pad;
};

struct StreamBinding {
  uint32_t address = 0;  // guest physical
  uint32_t size = 0;     // bytes, from the vertex buffer's fetch constant
  uint32_t offset = 0, stride = 0;
  uint32_t endian = 0;   // fetch constant endian mode (xenos::Endian)
};

enum class CommandKind : uint8_t { kDraw, kClear, kResolve, kQuery };

constexpr uint8_t kNoDrawList = 0xFF;

struct ConstantUse;  // shaders.h

struct DrawCommand {
  bool indexed = false;
  bool index32 = false;
  uint32_t primitive = 0;
  int32_t base_vertex = 0;
  uint32_t start = 0, count = 0;
  uint32_t index_address = 0, index_size = 0;  // guest physical, bytes
  // BeginVertices/EndVertices draws: stream 0 is CPU-written data copied into the arena.
  uint32_t inline_vertices = 0, inline_size = 0;
  // BeginIndexedVertices draws: the CPU-written indices, copied into the arena as well.
  uint32_t inline_indices = 0, inline_index_size = 0;
  bool is_inline = false;
  uint64_t vs_hash = 0, ps_hash = 0;
  uint64_t ps_ucode_hash = 0;  // Xenia's key, for comparisons with the emulator
  uint32_t regs = 0, fetch = 0, vs_consts = 0, ps_consts = 0;  // arena offsets
  // Float constant registers the shaders read: only these are copied (blocks are kAluSize, the rest
  // undefined).
  uint16_t vs_const_count = 256, ps_const_count = 256;
  const ConstantUse* vs_use = nullptr;  // the registers each shader reads (shaders.h); null = all
  const ConstantUse* ps_use = nullptr;
  uint32_t element_count = 0;
  VertexElement elements[kMaxVertexElements];
  StreamBinding streams[kMaxStreams];
  uint32_t render_targets[4] = {}, depth_stencil = 0;  // guest surface objects
  uint64_t data_hash = 0;  // sampled hash of the vertex/index data at capture (DrawDataHash)
  // --gtav_native_snapshot_draws: the vertices the draw reaches and its index slice, copied into the
  // arena at the D3D call (snap_index holds indices [start, start + count)).
  uint32_t snap_first = 0, snap_vertices = 0;  // vertices [snap_first, snap_first + snap_vertices)
  uint32_t snap_stream[kMaxStreams] = {};
  uint32_t snap_index = 0, snap_index_size = 0;
  uint32_t fence = 0;  // the device's next GPU fence value when the draw was issued (or its command buffer ran)
  bool light_fill = false;
};

// Hash of the exact guest bytes a draw reads (its index slice and the vertex range those indices
// reach, sampled to 32 places per range), to see whether the game rewrote that memory between the
// D3D call and the renderer reading it.
template <typename Translate>
uint64_t DrawDataHash(const DrawCommand& d, Translate&& physical) {
  uint64_t h = 1469598103934665603ull;
  auto mix = [&](const uint8_t* p, uint32_t size) {
    if (!p || !size) return;
    for (uint32_t k = 0; k < 32; k++) {
      uint32_t at = uint32_t(uint64_t(size) * k / 32);
      for (uint32_t b = 0; b < 16 && at + b < size; b++) h = (h ^ p[at + b]) * 1099511628211ull;
    }
  };
  if (d.is_inline) return h;
  uint64_t first=d.start,last=uint64_t(d.start)+d.count;
  if(!d.count||last>UINT32_MAX)return h;
  if (d.indexed && !d.inline_index_size) {
    uint32_t isz = d.index32 ? 4 : 2;
    if(!IndexSliceFits(d.start,d.count,isz,d.index_size)||!PhysicalSpanFits(d.index_address,d.index_size))return h;
    const uint8_t* ip = physical(d.index_address);
    if (!ip) return h;
    ip += size_t(d.start) * isz;
    mix(ip, d.count * isz);
    if(!IndexedVertexRange(ip,uint64_t(d.count)*isz,0,d.count,isz,d.primitive,d.base_vertex,first,last))return h;
  }
  for (const auto& s : d.streams) {
    if (!s.address || !s.stride) continue;
    uint64_t lo = s.offset + uint64_t(first) * s.stride, hi = s.offset + uint64_t(last) * s.stride;
    if (hi > s.size || lo >= hi || !PhysicalSpanFits(s.address,hi)) continue;
    if(const auto* ptr=physical(s.address))mix(ptr+lo,uint32_t(hi-lo));
  }
  return h;
}

struct ClearCommand {
  uint32_t flags = 0, color = 0, stencil = 0;
  float z = 1.0f;
  uint32_t regs = 0;  // arena offset of the register shadow (which RT is bound)
  // D3DRECTs passed to Clear (x1, y1, x2, y2); none: the whole viewport. The phone pass clears
  // only its corner of the screen this way.
  static constexpr uint32_t kMaxRects = 8;
  uint32_t rect_count = 0;
  int32_t rects[kMaxRects][4] = {};
};

struct ResolveCommand {
  uint32_t flags = 0, dest_texture = 0, regs = 0;
  uint32_t source_rect[4] = {};  // x1, y1, x2, y2 when has_rect
  bool has_rect = false;
  uint32_t dest_point[2] = {};  // destination x, y when has_point
  bool has_point = false;
  float clear_color[4] = {};  // for D3DRESOLVE_CLEARRENDERTARGET
  float clear_z = 0.0f;       // for D3DRESOLVE_CLEARDEPTHSTENCIL
  uint32_t dest_level = 0, dest_face = 0;  // mip level and cube face / array slice
  uint32_t dest_words[13] = {};  // dest texture object header + fetch constant (layout check)
  bool light_fill = false;
  uint32_t dest_bytes = 0, dest_epoch = 0, dest_pages = 0;
};

// D3D occlusion query Issue(BEGIN / END). The native renderer counts the samples the draws between
// them pass and publishes the count for the guest's GetData (see PublishQueryResult).
struct QueryCommand {
  uint32_t query = 0;   // guest D3DQuery object
  uint32_t serial = 0;  // which END of that query (counts per query object)
  bool begin = false;
};

struct Command {
  CommandKind kind;
  uint32_t index;  // into the per-kind vector
  // Guest physical PM4 write address when captured: inside a D3D command buffer while the game
  // records one (see OnCommandBufferRun); 0 for commands replayed from a recorded buffer.
  uint32_t pm4 = 0;
  uint8_t draw_list = kNoDrawList;
};

// Append-only bytes without std::vector's zero fill: a frame pushes tens of MB of register
// shadows and constants, and packets are recycled (TakeSpare), so the capacity is kept.
inline std::atomic<uint64_t> g_arena_grows{0}, g_arena_grow_bytes{0};  // stats: reallocations, bytes moved
// Largest size an arena of each kind needed: a new arena starts there instead of growing up from
// 1 MB (each growth copied tens of MB in the open world: a hitch whenever a new packet was made).
inline std::atomic<size_t> g_arena_peak{0}, g_fence_arena_peak{0};
inline std::atomic<int64_t> g_arena_bytes{0}, g_arena_count{0};
inline std::atomic<uint32_t> g_writeback_epoch{0};
// Packet offsets reserve bit 31 for the fence arena. These limits never disable bounds.
inline constexpr size_t kArenaOffsetLimit=0x7fffffffu;
#if defined(__SWITCH__)
inline std::atomic<uint32_t> g_arena_growth_pct{25},g_arena_initial_mb{4},g_arena_spare_budget_mb{64};
#else
inline std::atomic<uint32_t> g_arena_growth_pct{50},g_arena_initial_mb{2047},g_arena_spare_budget_mb{2047};
#endif
inline std::atomic<uint64_t> g_arena_retries{0},g_arena_failures{0};
inline std::atomic<bool> g_arena_memory_pressure{false};


#if defined(__SWITCH__) || defined(GTAV_TEST_SEGMENTED_ARENA)
// Stable logical offsets; each appended span is contiguous, but the entire packet is not.
// A reservation for a multi-span snapshot reserves enough tail room for every append.
// Only retired/private arenas may recycle. No previously published allocation is moved.
class ByteArena {
  struct Block {
    std::unique_ptr<uint8_t[]> bytes;
    size_t cap=0, start=0, used=0;
  };
  static constexpr size_t kBlockSize=size_t(1)<<20;
 public:
  ByteArena() = default;
  explicit ByteArena(std::atomic<size_t>* peak):peak_(peak){}
  ByteArena(ByteArena&& o) noexcept { Move(o); }
  ByteArena& operator=(ByteArena&& o) noexcept {
    if(this!=&o){Release();Move(o);}return *this;
  }
  ~ByteArena(){Release();}
  size_t size() const {return size_;}
  size_t capacity() const {return cap_;}
  void clear(){size_=active_=0;}
  void Recycle(){
    recent_=std::max(size_,recent_-recent_/32);
    clear();
    const size_t budget=std::min(size_t(g_arena_memory_pressure.load()?0:g_arena_spare_budget_mb.load())<<20,
                                 2*recent_+kBlockSize);
    while(!blocks_.empty()&&cap_>budget)DropLast();
  }
  void Shrink(size_t n){
    if(!n)return;
    const size_t end=size_-std::min(n,size_);
    while(active_&&blocks_[active_-1].start>=end)--active_;
    if(active_)blocks_[active_-1].used=end-blocks_[active_-1].start;
    size_=end;
  }
  bool TryReserveAdditional(size_t n) noexcept {
    if(n>kArenaOffsetLimit-size_)return false;
    if(!n)return true;
    if(active_){
      const auto& tail=blocks_[active_-1];
      if(n<=tail.cap-tail.used)return true;
      // An empty reservation has no logical address yet.
      if(!tail.used)--active_;
    }
    size_t best=blocks_.size();
    for(size_t i=active_;i<blocks_.size();++i)
      if(blocks_[i].cap>=n&&(best==blocks_.size()||blocks_[i].cap<blocks_[best].cap))best=i;
    if(best==blocks_.size()){
      size_t cap=std::max(kBlockSize,n);
      std::unique_ptr<uint8_t[]> bytes(new(std::nothrow) uint8_t[cap]);
      if(!bytes&&cap!=n){++g_arena_retries;cap=n;bytes.reset(new(std::nothrow) uint8_t[cap]);}
      if(!bytes){
        while(blocks_.size()>active_)DropLast();
        ++g_arena_retries;cap=n;bytes.reset(new(std::nothrow) uint8_t[cap]);
      }
      if(!bytes)return false;
      try{blocks_.push_back({std::move(bytes),cap,0,0});}
      catch(const std::bad_alloc&){return false;}
      if(!cap_)++g_arena_count;
      cap_+=cap;g_arena_bytes+=int64_t(cap);++g_arena_grows;
      best=blocks_.size()-1;
    }
    std::swap(blocks_[active_],blocks_[best]);
    auto& tail=blocks_[active_++];
    tail.start=size_;tail.used=0;
    return true;
  }
  [[noreturn]] void AllocationFailure(size_t n) const {
    ++g_arena_failures;
    std::fprintf(stderr,"[diag:MEMORY] event=arena_allocation_failed owner=%s requested=%llu used=%llu capacity=%llu total_arena_bytes=%lld segmented=true\n",
      peak_==&g_fence_arena_peak?"fence":"packet",(unsigned long long)n,
      (unsigned long long)size_,(unsigned long long)cap_,(long long)g_arena_bytes.load());
    std::fflush(stderr);throw std::bad_alloc();
  }
  void ReserveAdditional(size_t n){if(!TryReserveAdditional(n))AllocationFailure(n);}
  uint8_t* Grow(size_t n){
    if(!n)return nullptr;
    ReserveAdditional(n);
    auto& tail=blocks_[active_-1];
    auto* ptr=tail.bytes.get()+tail.used;
    tail.used+=n;size_+=n;
    for(size_t peak=peak_->load();size_>peak&&!peak_->compare_exchange_weak(peak,size_);){}
    return ptr;
  }
  const uint8_t* AtChecked(size_t offset,uint64_t bytes) const {
    if(!bytes||offset>=size_||bytes>size_-offset)return nullptr;
    // Active blocks are sorted by logical start. An empty reservation may be last.
    size_t lo=0,hi=active_;
    while(lo<hi){const size_t mid=lo+(hi-lo)/2;
      if(blocks_[mid].start<=offset)lo=mid+1;else hi=mid;}
    if(!lo)return nullptr;
    const auto& b=blocks_[lo-1];const size_t at=offset-b.start;
    return at<=b.used&&bytes<=b.used-at?b.bytes.get()+at:nullptr;
  }
  const uint8_t* At(size_t offset) const {return AtChecked(offset,1);}
  uint8_t* AtMutable(size_t offset){return const_cast<uint8_t*>(At(offset));}
 private:
  void DropLast(){
    const size_t cap=blocks_.back().cap;
    blocks_.pop_back();cap_-=cap;g_arena_bytes-=int64_t(cap);
    if(!cap_)--g_arena_count;
  }
  void Release(){while(!blocks_.empty())DropLast();size_=active_=recent_=0;}
  void Move(ByteArena& o) noexcept {
    blocks_=std::move(o.blocks_);
    size_=std::exchange(o.size_,0);cap_=std::exchange(o.cap_,0);
    active_=std::exchange(o.active_,0);recent_=std::exchange(o.recent_,0);peak_=o.peak_;
  }
  std::vector<Block> blocks_;
  size_t size_=0,cap_=0,active_=0,recent_=0;
  std::atomic<size_t>* peak_=&g_arena_peak;
};
#else
class ByteArena {
 public:
  ByteArena() = default;
  explicit ByteArena(std::atomic<size_t>* peak) : peak_(peak) {}
  ByteArena(ByteArena&& o) noexcept
      : buf_(std::move(o.buf_)), size_(o.size_), cap_(o.cap_), recent_(o.recent_), peak_(o.peak_) {
    o.size_ = o.cap_ = o.recent_ = 0;
  }
  ByteArena& operator=(ByteArena&& o) noexcept {
    if (this != &o) {
      Release();
      buf_ = std::move(o.buf_), size_ = o.size_, cap_ = o.cap_, recent_ = o.recent_, peak_ = o.peak_;
      o.size_ = o.cap_ = o.recent_ = 0;
    }
    return *this;
  }
  ~ByteArena() { Release(); }
  uint8_t* data() { return buf_.get(); }
  const uint8_t* data() const { return buf_.get(); }
  const uint8_t* AtChecked(size_t offset,uint64_t bytes) const {
    return bytes && offset<=size_ && bytes<=size_-offset ? data()+offset : nullptr;
  }
  uint8_t* AtMutable(size_t offset) { return offset<size_ ? data()+offset : nullptr; }
  const uint8_t* At(size_t offset) const { return offset<size_ ? data()+offset : nullptr; }
  size_t size() const { return size_; }
  void clear() { size_ = 0; }
  size_t capacity() const { return cap_; }
  // Called only on retired or otherwise private arenas.
  void Recycle() {
    constexpr size_t kStep=size_t(1)<<20;
    recent_=std::max(size_,recent_-recent_/32);
    size_=0;
    if(cap_<=2*recent_+kStep)return;
    // Do not allocate a new block merely to discard a large idle allocation.
    Release();
    buf_.reset();cap_=0;
  }
  void Shrink(size_t n) { size_ -= std::min(n, size_); }
  bool TryReserveAdditional(size_t n) noexcept {
    if(n>kArenaOffsetLimit-size_)return false;
    const size_t need=size_+n;
    if(need<=cap_)return true;
    constexpr size_t kStep=size_t(1)<<20;
    const size_t growth=cap_*std::min(50u,g_arena_growth_pct.load(std::memory_order_relaxed))/100;
    const size_t initial=std::min(peak_->load(std::memory_order_relaxed),
                                  size_t(std::clamp(g_arena_initial_mb.load(std::memory_order_relaxed),1u,2047u))<<20);
    auto round=[](size_t v){
      constexpr size_t step=size_t(1)<<20;
      return v>kArenaOffsetLimit-(step-1)?kArenaOffsetLimit:(v+step-1)&~(step-1);
    };
    const size_t preferred=round(std::max(need,cap_?std::min(kArenaOffsetLimit,cap_+growth):std::max(kStep,initial)));
    size_t cap=preferred;
    std::unique_ptr<uint8_t[]> buf(new(std::nothrow) uint8_t[cap]);
    if(!buf&&cap!=round(need)){
      ++g_arena_retries;cap=round(need);buf.reset(new(std::nothrow) uint8_t[cap]);
    }
    if(!buf&&cap!=need){
      ++g_arena_retries;cap=need;buf.reset(new(std::nothrow) uint8_t[cap]);
    }
    if(!buf)return false;
    if(size_)std::memcpy(buf.get(),buf_.get(),size_);
    g_arena_grows++;g_arena_grow_bytes+=size_;
    g_arena_bytes+=int64_t(cap)-int64_t(cap_);
    if(!cap_)g_arena_count++;
    buf_=std::move(buf);cap_=cap;
    for(size_t peak=peak_->load();need>peak&&!peak_->compare_exchange_weak(peak,need);){}
    return true;
  }
  [[noreturn]] void AllocationFailure(size_t n) const {
    ++g_arena_failures;
    // Use the already-open crash stderr, not the allocation-heavy async logger.
    std::fprintf(stderr,"[diag:MEMORY] event=arena_allocation_failed owner=%s requested=%llu used=%llu capacity=%llu total_arena_bytes=%lld\n",
        peak_==&g_fence_arena_peak?"fence":"packet",(unsigned long long)n,
        (unsigned long long)size_,(unsigned long long)cap_,(long long)g_arena_bytes.load());
    std::fflush(stderr);
    // Never let a partial snapshot or an invalid offset escape on irrecoverable failure.
    throw std::bad_alloc();
  }
  void ReserveAdditional(size_t n) { if(!TryReserveAdditional(n))AllocationFailure(n); }
  uint8_t* Grow(size_t n) {
    ReserveAdditional(n);
    uint8_t* p=buf_?buf_.get()+size_:nullptr;
    size_+=n;return p;
  }

 private:
  void Release() {
    if (cap_) g_arena_bytes -= int64_t(cap_), g_arena_count--;
  }
  std::unique_ptr<uint8_t[]> buf_;
  size_t size_ = 0, cap_ = 0, recent_ = 0;
  std::atomic<size_t>* peak_ = &g_arena_peak;
};

#endif

struct FramePacket {
  uint64_t index = 0;
  std::vector<Command> commands;
  std::vector<DrawCommand> draws;
  std::vector<ClearCommand> clears;
  std::vector<ResolveCommand> resolves;
  std::vector<QueryCommand> queries;
  ByteArena arena;
  // Draw data the command processor copied at GPU fences (capture.cpp ApplyFenceCopies): handed
  // over whole, addressed with kFenceBit set in the offset.
  ByteArena fence_arena{&g_fence_arena_peak};
  static constexpr uint32_t kFenceBit = 0x80000000u;
  uint32_t front_buffer = 0;  // guest texture object passed to Swap
  uint32_t end_fence = 0;  // the device's next GPU fence value at Swap: every fence below it was issued in the frame

  uint32_t Push(const void* data, uint32_t size) {
    uint32_t at = uint32_t(arena.size());
    if(size)std::memcpy(arena.Grow(size), data, size);
    return at;
  }
  // Empties the packet but keeps every buffer's capacity for the next frame.
  void Clear() {
    index = 0;
    commands.clear();
    draws.clear();
    clears.clear();
    resolves.clear();
    queries.clear();
    arena.Recycle();
    fence_arena.Recycle();
    front_buffer = 0;
    end_fence = 0;
  }
  const uint8_t* AtChecked(uint32_t offset,uint64_t bytes) const {
    const auto& a=(offset&kFenceBit)?fence_arena:arena;
    const uint64_t off=offset&~kFenceBit;
    return a.AtChecked(size_t(off),bytes);
  }
  const uint8_t* At(uint32_t offset) const {
    return offset & kFenceBit ? fence_arena.At(offset & ~kFenceBit) : arena.At(offset);
  }
};

}  // namespace gtav::native
