// GTA V-Port 0.0.1 revision 2. Fixed storage, render-thread ownership.
// No guest memory or GPU resources retained; all records are copied scalars.
#pragma once
#include <array>
#include <cstdint>
#include <cstddef>
#include <algorithm>
namespace gtav::native {
struct DiagFrame {
  uint64_t frame=0,tick=0;
  uint32_t draws=0,skipped=0,missing_vs=0,missing_ps=0,pending=0,pipelines=0,textures=0;
  uint32_t clears=0,resolves=0,front=0;
  float record_ms=0,slot_ms=0;
  bool held=false,has_front=false;
  uint32_t external=0; // bit 0 memory, bit 1 storage, bit 2 audio
};
class DiagHistory {
 public:
  static constexpr size_t kCapacity=512;
  void Push(const DiagFrame& f) { data_[next_]=f;next_=(next_+1)%kCapacity;count_=std::min(count_+1,kCapacity); }
  template<class Fn> void Recent(uint64_t now,uint64_t span,Fn fn) const {
    const size_t first=(next_+kCapacity-count_)%kCapacity;
    for(size_t i=0;i<count_;++i){const auto& f=data_[(first+i)%kCapacity];if(f.tick<=now&&now-f.tick<=span)fn(f);}
  }
  void Clear(){next_=count_=0;}
  size_t Size()const{return count_;}
 private:
  std::array<DiagFrame,kCapacity> data_{};
  size_t next_=0,count_=0;
};
enum class DiagReason {None,Manual,ShaderUnavailable,PipelinePending,ActiveSlowFrame,NoFront,MemoryPressure,StorageLatency,AudioStall};
class DiagTrigger {
 public:
  DiagReason Update(const DiagFrame& f,uint64_t freq,bool manual,bool active) {
    if(!freq)return DiagReason::None;
    if(manual) { last_=f.tick; pending_=slow_=no_front_=0;external_=0; return DiagReason::Manual; }
    if(!active){pending_=slow_=no_front_=0;external_=0;return DiagReason::None;}
    for(unsigned i=0;i<3;i++){
      const unsigned bit=1u<<i;
      if(f.external&bit){external_|=bit;external_ticks_[i]=f.tick;}
      if((external_&bit)&&(f.tick<external_ticks_[i]||f.tick-external_ticks_[i]>10*freq))external_&=~bit;
    }
    pending_=f.pending?std::min(pending_+1,120u):0;
    slow_=(f.record_ms+f.slot_ms>80.f)?std::min(slow_+1,120u):0;
    no_front_=!f.has_front?std::min(no_front_+1,120u):0;
    // Startup and routine first pipeline compilation are not automatically classified as bugs.
    if(f.frame<300 || (last_&&f.tick>=last_&&f.tick-last_<30*freq))return DiagReason::None;
    DiagReason r=DiagReason::None;
    if(f.missing_vs||f.missing_ps)r=DiagReason::ShaderUnavailable;
    else if(external_&1)r=DiagReason::MemoryPressure;
    else if(external_&2)r=DiagReason::StorageLatency;
    else if(external_&4)r=DiagReason::AudioStall;
    else if(pending_>=8)r=DiagReason::PipelinePending;
    else if(no_front_>=8)r=DiagReason::NoFront;
    else if(slow_>=10)r=DiagReason::ActiveSlowFrame;
    if(r!=DiagReason::None){last_=f.tick;pending_=slow_=no_front_=0;external_=0;}
    return r;
  }
 private:
  uint64_t last_=0;std::array<uint64_t,3> external_ticks_{};unsigned pending_=0,slow_=0,no_front_=0,external_=0;
};
inline const char* DiagReasonName(DiagReason r) {
 switch(r){case DiagReason::Manual:return "manual_graphics";case DiagReason::ShaderUnavailable:return "shader_unavailable";
 case DiagReason::PipelinePending:return "pipeline_pending_sustained";case DiagReason::ActiveSlowFrame:return "active_slow_frame_suspected";
 case DiagReason::NoFront:return "no_front_sustained";case DiagReason::MemoryPressure:return "process_memory_pressure_suspected";case DiagReason::StorageLatency:return "storage_latency_sustained";case DiagReason::AudioStall:return "audio_stall_observed";default:return "none";}
}
}
