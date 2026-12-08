#include "story_loading_gate.h"
#include <rex/cvar.h>
#include <rex/logging.h>
#include <chrono>
#include <mutex>
REXCVAR_DEFINE_DOUBLE(gtav_story_loading_min_seconds,10.0,"GTAV",
 "Switch: minimum time of the original loading screen in polled story transitions (0 disables; 0..120 seconds)");
namespace {
gtav::StoryLoadingGate gate;
std::mutex gate_mutex;
bool waiting=false;
bool deferred_completion=false;
uint32_t last_observed_mode=~0u;
uint64_t NowMs(){
 return uint64_t(std::chrono::duration_cast<std::chrono::milliseconds>(
   std::chrono::steady_clock::now().time_since_epoch()).count());
}
}
extern "C" void GtavObserveStoryLoading(uint32_t mode){
 std::lock_guard lock(gate_mutex);
 const auto now=NowMs();
 if(mode!=last_observed_mode){
   REXLOG_INFO("[diag:BOOT] event=story_loading_observe mode={} previous={} monotonic_ms={}",mode,last_observed_mode,now);
   last_observed_mode=mode;
 }
 gate.Observe(mode!=0,now);
 if(!mode){waiting=false;deferred_completion=false;}
}
extern "C" bool GtavStoryLoadingWait(uint32_t mode){
 const auto seconds=REXCVAR_GET(gtav_story_loading_min_seconds);
 std::lock_guard lock(gate_mutex);
 const auto now=NowMs();
 const bool wait=gate.Wait(mode!=0,now,seconds);
 if(wait!=waiting){
  REXLOG_INFO("[diag:BOOT] event=story_loading_gate waiting={} mode={} elapsed_ms={} minimum_seconds={}",wait,mode,now>=gate.start?now-gate.start:0,seconds);
  waiting=wait;
 }
 return wait;
}

extern "C" bool GtavStoryLoadingHasDeferred(uint32_t mode){
 std::lock_guard lock(gate_mutex);
 if(!mode){gate.Observe(false,NowMs());deferred_completion=false;}
 return deferred_completion;
}
extern "C" bool GtavStoryLoadingDeferCompletion(uint32_t mode){
 const auto seconds=REXCVAR_GET(gtav_story_loading_min_seconds);
 std::lock_guard lock(gate_mutex);
 const auto now=NowMs();
 const bool wait=gate.Wait(mode!=0,now,seconds);
 if(wait!=deferred_completion)
  REXLOG_INFO("[diag:BOOT] event=story_loading_completion deferred={} mode={} elapsed_ms={} minimum_seconds={}",wait,mode,now>=gate.start?now-gate.start:0,seconds);
 deferred_completion=wait;
 return wait;
}
