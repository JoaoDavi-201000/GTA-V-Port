// Single bounded worker: no per-capture thread/TLS/profiler-slot accumulation.
#pragma once
#include <condition_variable>
#include <functional>
#include <mutex>
#include <thread>
#include <utility>
namespace gtav::native {
class DiagShotWorker {
 public:
  ~DiagShotWorker(){Stop();}
  bool TryPost(std::function<void()> job){
    std::lock_guard lock(m_);
    if(stopping_||busy_||pending_||!job)return false;
    if(!thread_.joinable()){
      try{thread_=std::thread([this]{Run();});}catch(...){return false;}
    }
    pending_=std::move(job);cv_.notify_one();return true;
  }
  void Stop(){
    {std::lock_guard lock(m_);stopping_=true;cv_.notify_one();}
    if(thread_.joinable())thread_.join();
  }
 private:
  void Run(){
    for(;;){
      std::function<void()> job;
      {std::unique_lock lock(m_);cv_.wait(lock,[&]{return stopping_||bool(pending_);});
       if(!pending_)return;
       job=std::move(pending_);pending_=nullptr;busy_=true;}
      try{job();}catch(...){}
      {std::lock_guard lock(m_);busy_=false;}
    }
  }
  std::mutex m_;
  std::condition_variable cv_;
  std::function<void()> pending_;
  std::thread thread_;
  bool busy_=false,stopping_=false;
};
}
