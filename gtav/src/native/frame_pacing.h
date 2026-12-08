// GTA V-Port 0.0.1 - bounded pacing samples, render-thread owned.
// Queued and new-front intervals are NOT display/scanout measurements.
#pragma once
#include <algorithm>
#include <array>
#include <cmath>
#include <cstdint>
#include <cstddef>
namespace gtav::native {
struct PacingSummary { size_t count=0, omitted=0; double mean=0,p50=0,p95=0,p99=0,one_percent_low=0; };
class FramePacing {
 public:
  void Add(double now_ms) {
    if (!std::isfinite(now_ms)) { ++omitted_; return; }
    if (have_previous_) {
      const double delta=now_ms-previous_;
      if (delta>0 && count_<samples_.size()) samples_[count_++]=delta;
      else ++omitted_;
    }
    previous_=now_ms; have_previous_=true;
  }
  // Discard a discontinuity, not a valid slow active frame.
  void Reset() { count_=omitted_=0; have_previous_=false; previous_=0; }
  PacingSummary Take() {
    PacingSummary r; r.count=count_; r.omitted=omitted_;
    if (count_) {
      std::sort(samples_.begin(),samples_.begin()+count_);
      double total=0; for(size_t i=0;i<count_;++i)total+=samples_[i];
      r.mean=total/count_;
      auto percentile=[&](double p) { return samples_[std::max<size_t>(1,size_t(std::ceil(p*count_)))-1]; };
      r.p50=percentile(.5);r.p95=percentile(.95);r.p99=percentile(.99);
      const size_t worst=std::max<size_t>(1,(count_+99)/100);
      double slow=0; for(size_t i=count_-worst;i<count_;++i)slow+=samples_[i];
      r.one_percent_low=1000.0*worst/slow;
    }
    count_=omitted_=0;return r;
  }
 private:
  std::array<double,256> samples_{};
  size_t count_=0,omitted_=0;
  bool have_previous_=false;
  double previous_=0;
};
}
