#include <rex/gtav_port_version.h>
/**
 * @file        core/log_nonblocking.cpp
 * @brief       Non-blocking rotating file sink (log_nonblocking)
 *
 * @license     BSD 3-Clause License
 *              See LICENSE file in the project root for full license text.
 *
 * Why: with the synchronous rotating_file_sink_mt, the thread that logs formats the line, takes the
 * sink mutex and writes to the SD card itself (fwrite, and fflush on every warn line because of
 * flush_on(warn)). Stack sampling during a Feros firefight found the "GPU ring native" thread, the
 * CPU bottleneck, spending ~14 % of its time in frames over 45 ms inside fsdev_write/fsdev_seek,
 * at only ~27 lines/s. log_async (spdlog's queue) is no answer on Horizon: its overflow policy blocks
 * and its pool thread inherits a priority at which it starves (see logging.cpp, log_async).
 *
 * Design (log_nonblocking = true):
 *   - The logging thread formats the line itself, with a per-thread clone of the sink's formatter
 *     (no lock), and pushes the text into a lock-free multi-producer byte ring (log_ring.h). That is
 *     all it does: no mutex, no stdio, no SD. If the ring is full the line is dropped and counted.
 *   - flush() (called on every warn line through flush_on, and by spdlog's flush_every thread) only
 *     raises a flag that makes the writer run its next batch early.
 *   - A dedicated writer thread (libnx threadCreate on Switch, never std::thread there) wakes every
 *     20 ms, and every log_nonblocking_interval_ms (or earlier on a flush request or when the ring is
 *     half full) moves everything queued into a 256 KB batch, writes it with one fwrite per batch and
 *     one fflush, and rotates the file like rotating_file_sink (base.log -> base.1.log ...). Its
 *     priority is explicit (log_nonblocking_priority, 0x2C by default: below the audio output and XMA
 *     threads 0x2B so it never delays them, level with presentation/ring 0x2C, above the guest threads
 *     0x3B; it is mostly blocked in the fs IPC, and if starved it only drops lines) and its core mask
 *     keeps it off core 2, the core masseffect_exclusive_core gives to the game's main thread.
 *   - Drops are reported in the file by the writer ("[log] N lines dropped ...").
 *   - Orderly exit: FlushLogging() drains synchronously from the calling thread. Crash paths
 *     (RexSwitchCrashLog: abort, exit, std::terminate, fatal faults) call RexLogEmergencyDrain(),
 *     which waits at most ~300 ms for the writer to finish its batch, then writes what is queued
 *     without rotating (no fopen/rename, so no malloc, in a context where the heap lock may be held).
 *
 * Known limits:
 *   - A thread suspended between reserving and publishing its record holds back the lines behind it
 *     until it resumes (they are not lost; the ring may fill and drop meanwhile).
 *   - Each thread that logs leaks one small formatter clone when it exits (no thread_local
 *     destructors on purpose: they are not something to rely on for guest threads on Horizon).
 *   - Lines longer than 16 KB are truncated.
 */

#include "log_nonblocking.h"

#include <algorithm>
#include <array>
#include <string_view>
#include <atomic>
#include <chrono>
#include <cinttypes>
#include <cstdio>
#include <cstring>
#include <mutex>
#include <thread>
#include <system_error>

#include <spdlog/details/os.h>
#include <spdlog/pattern_formatter.h>
#include <spdlog/sinks/rotating_file_sink.h>

#include "log_ring.h"
#include "log_session_layout.h"
#include <limits>
#include <cerrno>

#ifdef __SWITCH__
#include <switch.h>
// switch_perf.cpp (in the executable): the name shown for the thread in logs/rex/rex_profile.log.
extern "C" void RexSwitchPerfSetThreadName(u32 handle, const char* name);
#endif

namespace rex::log_nb {

namespace {

constexpr size_t kMaxLineBytes = 16 * 1024;
constexpr size_t kBatchBytes = 256 * 1024;
constexpr size_t kFileBufferBytes = 64 * 1024;
constexpr uint32_t kStepMs = 20;

// true on the writer thread (trivial thread_local: no destructor involved).
thread_local bool t_is_writer = false;

void SleepMs(uint32_t ms) {
#ifdef __SWITCH__
  svcSleepThread(static_cast<int64_t>(ms) * 1000000LL);
#else
  std::this_thread::sleep_for(std::chrono::milliseconds(ms));
#endif
}

class NonblockingFileSink;
std::atomic<NonblockingFileSink*> g_sink{nullptr};

class NonblockingFileSink final : public spdlog::sinks::sink {
 public:
  explicit NonblockingFileSink(const NonblockingFileSinkOptions& opts)
      : opts_(opts),
        ring_(std::max<size_t>(opts.ring_bytes, kBatchBytes)),
        formatter_(std::make_unique<spdlog::pattern_formatter>()) {
    batch_.reset(new char[kBatchBytes]);
    file_buffer_.reset(new char[kFileBufferBytes]);
  }

  ~NonblockingFileSink() override {
    Stop();
    if (file_) std::fclose(file_);
    for (auto& c : categories_) if (c.file) std::fclose(c.file);
    if (capture_) std::fclose(capture_);
  }

  bool Open() {
    file_ = std::fopen(opts_.path.c_str(), opts_.session_reuse && opts_.session_reset && !(opts_.early_reset_mask&REX_SESSION_PRIMARY_BIT) ? "wb" : "ab");
    if (!file_) return false;
    if (opts_.session_reuse) OpenCategories();
    std::setvbuf(file_, file_buffer_.get(), _IOFBF, kFileBufferBytes);
    file_size_=ExistingSize(file_);
    if(!opts_.session_reuse&&file_size_==std::numeric_limits<size_t>::max())return false;
    if (opts_.session_reuse && file_size_==0) {
      char note[128];
      int n = std::snprintf(note, sizeof(note), GTA_V_PORT_LOG_ID " | session=%016" PRIx64 "\n", opts_.session_id);
      if (n > 0 && size_t(n) < sizeof(note)) WriteRaw(note, size_t(n), false);
    }
    return true;
  }

  bool Start() {
    stop_.store(false, std::memory_order_relaxed);
    if (opts_.synchronous) return true;
#ifdef __SWITCH__
    if (R_FAILED(threadCreate(&thread_, &NonblockingFileSink::ThreadEntry, this, nullptr, 64 * 1024,
                              opts_.writer_priority, -2))) {
      return false;
    }
    RexSwitchPerfSetThreadName(thread_.handle, "log writer");
    const u32 mask = static_cast<u32>(opts_.writer_core_mask & 0x7);
    if (mask) {
      // The ideal core has to be inside the mask: take the lowest core of the mask.
      s32 ideal = 0;
      while (!(mask & (1u << ideal))) ++ideal;
      svcSetThreadCoreMask(thread_.handle, ideal, mask);
    }
    if (R_FAILED(threadStart(&thread_))) {
      threadClose(&thread_);
      return false;
    }
    thread_started_ = true;
#else
    try { thread_ = std::thread([this] { Run(); }); } catch (const std::system_error&) { return false; }
    thread_started_ = true;
#endif
    return true;
  }

  void EnableSynchronousFallback() { opts_.synchronous = true; }

  void Stop() {
    if (!thread_started_) { if (opts_.synchronous) DrainSync(false); return; }
    stop_.store(true, std::memory_order_release);
#ifdef __SWITCH__
    threadWaitForExit(&thread_);
    threadClose(&thread_);
#else
    if (thread_.joinable()) thread_.join();
#endif
    thread_started_ = false;
  }

  // --- spdlog::sinks::sink -----------------------------------------------------------------------

  void log(const spdlog::details::log_msg& msg) override {
    spdlog::memory_buf_t text;
    FormatterForThisThread()->format(msg, text);
    size_t n = text.size();
    if (n > kMaxLineBytes) {
      truncated_lines_.fetch_add(1, std::memory_order_relaxed);
      n = kMaxLineBytes;
      text[n - 1] = '\n';
    }
    const std::string_view line(text.data(),n);
    const bool priority=opts_.session_reuse&&(msg.level>=spdlog::level::err||
        (line.find("[diag:CAPTURE]")!=line.npos&&line.find(" fanout=1 ")!=line.npos));
    // CAS-enforced headroom. It improves marker admission under load, but multiple priority
    // records can still exhaust the ring; those losses are reported separately.
    const size_t reserve=opts_.session_reuse&&!priority?std::min<size_t>(65536,ring_.capacity()/8):0;
    if (!ring_.Push(text.data(), n,reserve)) {
      if(priority)dropped_priority_.fetch_add(1,std::memory_order_relaxed);
      dropped_lines_.fetch_add(1, std::memory_order_relaxed);
      dropped_bytes_.fetch_add(n, std::memory_order_relaxed);
      urgent_.store(true, std::memory_order_relaxed);
      return;
    }
    if (opts_.synchronous) DrainSync(false);
    else if (ring_.used() > ring_.capacity() / 2) urgent_.store(true, std::memory_order_relaxed);
  }

  // Never touches the file: the writer picks the request up within one step (20 ms).
  void flush() override { if (opts_.synchronous) DrainSync(false); else urgent_.store(true, std::memory_order_relaxed); }

  void set_pattern(const std::string& pattern) override {
    set_formatter(std::make_unique<spdlog::pattern_formatter>(pattern));
  }

  void set_formatter(std::unique_ptr<spdlog::formatter> f) override {
    std::lock_guard lock(formatter_mutex_);
    formatter_ = std::move(f);
    formatter_generation_.fetch_add(1, std::memory_order_release);
  }

  // --- draining ----------------------------------------------------------------------------------

  // Synchronous drain from any thread. crash: bounded wait, no rotation, never from the writer.
  void DrainSync(bool crash) {
    if (crash && t_is_writer) return;  // the writer faulted, maybe holding the file: leave it
    const uint32_t max_wait_ms = crash ? 300 : 5000;
    if (!LockFile(max_wait_ms)) return;
    if (crash) {
      static const char kNote[] = "[log] crash: emergency drain of the non-blocking log follows\n";
      WriteRaw(kNote, sizeof(kNote) - 1, /*allow_rotate=*/false);
    }
    WriteQueued(/*allow_rotate=*/!crash, /*route=*/true);
    CheckedFlush(file_);
    FlushCategories();
    UnlockFile();
  }

  // Developer USB file channel (app/src/me_usb_files.cpp): Horizon's FS refuses a second open of a file that is
  // open for writing, so the current log cannot be read by path while the game runs. With the file lock held,
  // write what is queued, close the file, read [offset, offset + len) through a read-only handle, and reopen it
  // for appending (as Rotate does). -1: path is not the current log; -2: lock busy; -3: the file cannot be read.
  // *size_out (if given) is the file size after the queued lines were written.
  int64_t ReadCurrentFile(const char* path, uint64_t offset, void* buf, size_t len, uint64_t* size_out) {
    if (!SamePath(path, opts_.path.c_str())) return -1;
    if (!LockFile(2000)) return -2;
    WriteQueued(/*allow_rotate=*/false, /*route=*/true);
    FlushCategories();
    if (file_) {
      std::fclose(file_);
      file_ = nullptr;
    }
    int64_t got = -3;
    if (std::FILE* r = std::fopen(opts_.path.c_str(), "rb")) {
      std::fseek(r, 0, SEEK_END);
      const long end = std::ftell(r);
      const uint64_t size = end > 0 ? static_cast<uint64_t>(end) : 0;
      if (size_out) *size_out = size;
      got = 0;
      if (buf && len && offset < size && std::fseek(r, static_cast<long>(offset), SEEK_SET) == 0) {
        got = static_cast<int64_t>(std::fread(buf, 1, std::min<uint64_t>(len, size - offset), r));
      }
      std::fclose(r);
    }
    file_ = std::fopen(opts_.path.c_str(), "ab");
    if (file_) std::setvbuf(file_, file_buffer_.get(), _IOFBF, kFileBufferBytes);
    UnlockFile();
    return got;
  }

 private:
  // Same file: equal after dropping a leading "sdmc:" and collapsing repeated '/'.
  static bool SamePath(const char* a, const char* b) {
    auto skip_device = [](const char* p) { return std::strncmp(p, "sdmc:", 5) == 0 ? p + 5 : p; };
    if (!a || !b) return false;
    a = skip_device(a);
    b = skip_device(b);
    for (;;) {
      while (a[0] == '/' && a[1] == '/') ++a;
      while (b[0] == '/' && b[1] == '/') ++b;
      if (*a != *b) return false;
      if (!*a) return true;
      ++a;
      ++b;
    }
  }

#ifdef __SWITCH__
  static void ThreadEntry(void* arg) { static_cast<NonblockingFileSink*>(arg)->Run(); }
#endif

  void Run() {
    t_is_writer = true;
    using Clock = std::chrono::steady_clock;
    auto last = Clock::now();
    const auto interval = std::chrono::milliseconds(opts_.interval_ms);
    for (;;) {
      const bool stopping = stop_.load(std::memory_order_acquire);
      const auto now = Clock::now();
      if (stopping || urgent_.load(std::memory_order_relaxed) || now - last >= interval) {
        urgent_.store(false, std::memory_order_relaxed);
        last = now;
        if (LockFile(stopping ? 5000 : 0)) {
          WriteQueued(/*allow_rotate=*/true);
          CheckedFlush(file_);
          FlushCategories();
          UnlockFile();
        }
      }
      if (stopping) break;
      SleepMs(kStepMs);
    }
  }

  // The file lock serializes the consumers of the ring (the writer and the synchronous drains) and
  // the use of file_. It is never taken by a thread that only logs. Waiting sleeps, never spins:
  // a spinning high-priority thread would starve the holder on Horizon.
  bool LockFile(uint32_t max_wait_ms) {
    for (uint32_t waited = 0;; ++waited) {
      bool expected = false;
      if (file_busy_.compare_exchange_strong(expected, true, std::memory_order_acquire)) return true;
      if (waited >= max_wait_ms) return false;
      SleepMs(1);
    }
  }
  void UnlockFile() { file_busy_.store(false, std::memory_order_release); }

  // With the file lock held.
  void WriteQueued(bool allow_rotate, bool route = false) {
    for (;;) {
      const size_t n = ring_.Pop(batch_.get(), kBatchBytes);
      if (n == 0) break;
      WriteRaw(batch_.get(), n, allow_rotate);
      if (opts_.session_reuse && (allow_rotate || route)) RouteCategories(batch_.get(), n);
    }
    const uint64_t truncated = truncated_lines_.exchange(0, std::memory_order_relaxed);
    if (truncated && opts_.session_reuse) {
      char note[128];
      int n = std::snprintf(note, sizeof(note), "[diag:ERRORS] truncated_lines=%" PRIu64 "\n", truncated);
      if (n > 0 && size_t(n) < sizeof(note)) {
        WriteRaw(note, size_t(n), allow_rotate);
        if (allow_rotate || route) CategoryLine(categories_[7], {note, size_t(n)});
      }
    }
    const uint64_t lines = dropped_lines_.exchange(0, std::memory_order_relaxed);
    if (lines) {
      const uint64_t bytes = dropped_bytes_.exchange(0, std::memory_order_relaxed);
      char note[192];
      const int len = std::snprintf(note, sizeof(note),
                                    "[log] %" PRIu64 " lines (%" PRIu64
                                    " bytes) dropped: the non-blocking log ring (%zu KB) was full\n",
                                    lines, bytes, ring_.capacity() / 1024);
      if (len > 0) {
        size_t n = std::min(sizeof(note) - 1, static_cast<size_t>(len));
        WriteRaw(note, n, allow_rotate);
        if (opts_.session_reuse && (allow_rotate || route)) CategoryLine(categories_[7], {note,n});
      }
    }
    const uint64_t priority=dropped_priority_.exchange(0,std::memory_order_relaxed);
    if(priority&&opts_.session_reuse){
      char note[128];const int n=std::snprintf(note,sizeof(note),"[diag:ERRORS] dropped_priority_records=%" PRIu64 "\n",priority);
      if(n>0&&size_t(n)<sizeof(note)){WriteRaw(note,size_t(n),allow_rotate);if(allow_rotate||route)CategoryLine(categories_[7],{note,size_t(n)});}
    }

  }

  // With the file lock held. One fwrite per batch; rotation as in rotating_file_sink.
  void WriteRaw(const char* data, size_t n, bool allow_rotate) {
    if (opts_.session_reuse) {
      static constexpr char note[] = "[diag:ERRORS] session log capacity reached; subsequent primary records omitted\n";
      constexpr size_t reserve = sizeof(note) - 1;
      const size_t remaining = opts_.max_file_bytes > file_size_ ? opts_.max_file_bytes - file_size_ : 0;
      if (session_full_ || n > remaining || remaining - n < reserve) {
        if (!session_full_ && file_ && remaining >= reserve) file_size_ += CheckedWrite(file_, note, reserve);
        session_full_ = true;
        omitted_bytes_ += n;
        return;
      }
    }
    if (!opts_.session_reuse && allow_rotate && file_size_ > 0 && file_size_ + n > opts_.max_file_bytes) Rotate();
    file_size_ += CheckedWrite(file_, data, n);
  }

  struct Category { const char* name; FILE* file = nullptr; size_t bytes = 0; bool full = false; };
  std::array<Category, 12> categories_{{{"BOOT"}, {"PERFORMANCE"}, {"GRAPHICS"}, {"SHADERS"},
      {"RESOURCES"}, {"MEMORY"}, {"SYNC"}, {"ERRORS"}, {"CAPTURE"}, {"HARDWARE"}, {"STREAMING"}, {"AUDIO"}}};
  bool session_full_ = false;
  FILE* capture_ = nullptr;
  size_t capture_bytes_ = 0;
  std::array<char,kMaxLineBytes+4> capture_record_{};
  bool capture_full_ = false;
  uint64_t io_errors_ = 0, io_short_bytes_ = 0, omitted_bytes_ = 0;
  uint64_t last_reported_io_errors_ = 0, last_reported_omitted_bytes_ = 0;
  size_t CheckedWrite(FILE* f, const void* data, size_t n) {
    if (!f) { ++io_errors_; io_short_bytes_ += n; return 0; }
    const size_t got = std::fwrite(data, 1, n, f);
    if (got != n) { ++io_errors_; io_short_bytes_ += n - got; }
    return got;
  }
  void CheckedFlush(FILE* f) {
    if (f && std::fflush(f) != 0) ++io_errors_;
  }
  size_t ExistingSize(FILE* f) {
    if (std::fseek(f, 0, SEEK_END) != 0) { ++io_errors_; return std::numeric_limits<size_t>::max(); }
    const long n = std::ftell(f);
    if (n < 0) { ++io_errors_; return std::numeric_limits<size_t>::max(); }
    return size_t(n);
  }
  void CaptureLine(std::string_view line) {
    if (!capture_ || capture_full_) { omitted_bytes_ += line.size(); return; }
    // LXCP v2: 16-byte header (magic, version, uint64 session ID); each record: little-endian uint32 byte count, then UTF-8 metadata.
    const uint32_t n = uint32_t(line.size());
    const unsigned char size[4] = {uint8_t(n), uint8_t(n>>8), uint8_t(n>>16), uint8_t(n>>24)};
    if (capture_bytes_ + 4 + n > kCategoryCap) { capture_full_ = true; omitted_bytes_ += n; return; }
    // Emit one framed record rather than two independent writes. An abrupt OS kill can still truncate the tail.
    if(n>kMaxLineBytes){++io_errors_;return;}
    std::memcpy(capture_record_.data(),size,4);std::memcpy(capture_record_.data()+4,line.data(),n);
    const size_t wrote=CheckedWrite(capture_,capture_record_.data(),n+4);
    capture_bytes_+=wrote;
    if(wrote!=n+4)capture_full_=true;
  }
  static constexpr size_t kCategoryCap = 16u * 1024u * 1024u;
  void OpenCategories() {
    const auto pos = opts_.path.find_last_of("/\\");
    const std::string dir = pos == std::string::npos ? "" : opts_.path.substr(0, pos + 1);
    for (size_t i=0;i<categories_.size();++i) {
      auto& c=categories_[i];
      const bool reset=opts_.session_reset&&!(opts_.early_reset_mask&REX_SESSION_CATEGORY_BIT(i));
      c.file = std::fopen((dir + c.name + ".log").c_str(), reset ? "wb" : "ab");
      if (!c.file) { ++io_errors_; std::fprintf(stderr, "[diag:ERRORS] cannot open %s.log\n", c.name); }
      else {
        c.bytes = ExistingSize(c.file);
        if (c.bytes == 0) {
          char note[128];
          const int n = std::snprintf(note, sizeof(note), GTA_V_PORT_LOG_ID " | %s | session=%016" PRIx64 "\n", c.name, opts_.session_id);
          if (n > 0 && size_t(n) < sizeof(note)) c.bytes = CheckedWrite(c.file, note, size_t(n));
        }
      }
    }
    const std::string bin_path=dir+"CAPTURE.bin";
    const bool reset_bin=opts_.session_reset&&!(opts_.early_reset_mask&REX_SESSION_BINARY_BIT);
    unsigned char header[16]={'L','X','C','P',2,0,0,0};
    for(unsigned i=0;i<8;++i)header[8+i]=uint8_t(opts_.session_id>>(8*i));
    // Never append new records to a wrong-session or truncated binary stream. Keep the old bytes
    // for forensics. Existing nonempty streams must be readable and structurally valid.
    bool existing_ok=true;
    if(!reset_bin) {
      if(FILE* old=std::fopen(bin_path.c_str(),"rb")){
        const auto size=ExistingSize(old);
        if(size){
          unsigned char got[16];
          existing_ok=size>=sizeof(got)&&size<=kCategoryCap&&std::fseek(old,0,SEEK_SET)==0&&
              std::fread(got,1,sizeof(got),old)==sizeof(got)&&std::memcmp(got,header,sizeof(got))==0;
          size_t pos=sizeof(got);
          while(existing_ok&&pos<size){
            unsigned char len[4];
            if(size-pos<4||std::fread(len,1,4,old)!=4){existing_ok=false;break;}
            pos+=4;
            const uint32_t n=uint32_t(len[0])|(uint32_t(len[1])<<8)|(uint32_t(len[2])<<16)|(uint32_t(len[3])<<24);
            if(!n||n>kMaxLineBytes||n>size-pos||std::fseek(old,long(n),SEEK_CUR)!=0){existing_ok=false;break;}
            pos+=n;
          }
        }
        std::fclose(old);
      } else if(errno!=ENOENT)existing_ok=false;
    }
    if(!existing_ok){++io_errors_;capture_full_=true;std::fputs("[diag:ERRORS] invalid CAPTURE.bin preserved; binary logging disabled for this sink\n",stderr);return;}
    capture_=std::fopen(bin_path.c_str(),reset_bin?"wb":"ab");
    if(capture_){
      capture_bytes_=ExistingSize(capture_);
      if(!capture_bytes_)capture_bytes_=CheckedWrite(capture_,header,sizeof(header));
      capture_full_=capture_bytes_<sizeof(header)||capture_bytes_>=kCategoryCap;
    }else ++io_errors_;
  }
  void FlushCategories() {
    if (!opts_.session_reuse) return;
    for (auto& c : categories_) CheckedFlush(c.file);
    CheckedFlush(capture_);
    if (io_errors_ != last_reported_io_errors_ || omitted_bytes_ != last_reported_omitted_bytes_) {
      char note[192];
      const int n = std::snprintf(note, sizeof(note), "[diag:ERRORS] io_errors=%" PRIu64 " short_bytes=%" PRIu64 " capacity_omitted_bytes=%" PRIu64 "\n", io_errors_, io_short_bytes_, omitted_bytes_);
      // One aggregate per flush; retain emergency channel when an output file itself is unwritable.
      last_reported_io_errors_ = io_errors_;
      last_reported_omitted_bytes_ = omitted_bytes_;
      if (n > 0 && size_t(n) < sizeof(note)) {
        std::fputs(note, stderr);
        auto& c = categories_[7];
        if (c.file && c.bytes<=kCategoryCap && size_t(n)<=kCategoryCap-c.bytes) c.bytes += CheckedWrite(c.file, note, size_t(n));
      }
    }
  }
  void CategoryLine(Category& c, std::string_view line) {
    if (!c.file) { omitted_bytes_ += line.size(); return; }
    if (c.full) { omitted_bytes_ += line.size(); return; }
    static constexpr char note[] = "[diag:ERRORS] category capacity reached; subsequent records omitted\n";
    if (c.bytes>=kCategoryCap || line.size()+sizeof(note)-1>kCategoryCap-c.bytes) {
      if (c.bytes<=kCategoryCap && sizeof(note)-1<=kCategoryCap-c.bytes)
        c.bytes += CheckedWrite(c.file, note, sizeof(note) - 1);
      c.full = true;
      omitted_bytes_ += line.size();
      return;
    }
    c.bytes += CheckedWrite(c.file, line.data(), line.size());
  }
  // A single accepted marker fans out on the writer thread; no synchronous disk IO in the producer.
  // Crash files stay closed except for this bounded append, so the emergency path can still open them.
  void AppendMarkerFile(const std::string& path, std::string_view line) {
    FILE* f = std::fopen(path.c_str(), "ab");
    if (!f) { ++io_errors_; omitted_bytes_ += line.size(); return; }
    const size_t used = ExistingSize(f);
    constexpr size_t marker_cap=kCategoryCap-1024u*1024u; // reserve room for fatal crash records
    if (used <= marker_cap && line.size() <= marker_cap - used)
      CheckedWrite(f, line.data(), line.size());
    else omitted_bytes_ += line.size();
    CheckedFlush(f);
    if (std::fclose(f) != 0) ++io_errors_;
  }
  void RouteCategories(const char* data, size_t n) {
    std::string_view batch(data, n);
    while (!batch.empty()) {
      const size_t eol = batch.find('\n');
      const size_t take = eol == std::string_view::npos ? batch.size() : eol + 1;
      const auto line = batch.substr(0, take);
      batch.remove_prefix(take);
      const auto tag = line.find("[diag:");
      if (tag != std::string_view::npos) {
        const auto end = line.find(']', tag + 6);
        if (end != std::string_view::npos) {
          const auto name = line.substr(tag + 6, end - tag - 6);
          const bool marker = name == "CAPTURE" && line.find(" fanout=1 ") != std::string_view::npos;
          for (auto& c : categories_) if (marker || name == c.name) CategoryLine(c, line);
          if (name == "CAPTURE") CaptureLine(line);
          if (marker) {
            // A diagnostic capture is not a fatal event. Keep crash files exclusive.
            // stderr is already open, unlike the crash files. Markers are infrequent and bounded.
            std::fwrite(line.data(), 1, line.size(), stderr);
          }
        }
      }
      // Retain existing shader/backend errors, even if not yet explicitly instrumented.
      if (tag == std::string_view::npos &&
          (line.find("shader") != std::string_view::npos || line.find("pipeline") != std::string_view::npos))
        CategoryLine(categories_[3], line);
      if (line.find("[diag:ERRORS]") == std::string_view::npos &&
          (line.find("[error]") != std::string_view::npos || line.find("[warning]") != std::string_view::npos ||
           line.find("[warn]") != std::string_view::npos || line.find("[critical]") != std::string_view::npos ||
           line.find("event=module_unavailable") != std::string_view::npos || line.find("event=module_rejected") != std::string_view::npos ||
           line.find("event=missing_payload") != std::string_view::npos)) CategoryLine(categories_[7], line);
    }
  }

  // base.log -> base.1.log -> ... -> base.<max_files>.log (the oldest is removed), then a new base.log.
  void Rotate() {
    using spdlog::sinks::rotating_file_sink_st;
    if (file_) {
      std::fclose(file_);
      file_ = nullptr;
    }
    for (size_t i = opts_.max_files; i > 0; --i) {
      const spdlog::filename_t src = rotating_file_sink_st::calc_filename(opts_.path, i - 1);
      if (!spdlog::details::os::path_exists(src)) continue;
      const spdlog::filename_t target = rotating_file_sink_st::calc_filename(opts_.path, i);
      (void)spdlog::details::os::remove(target);
      (void)spdlog::details::os::rename(src, target);
    }
    file_ = std::fopen(opts_.path.c_str(), "wb");
    if (file_) std::setvbuf(file_, file_buffer_.get(), _IOFBF, kFileBufferBytes);
    file_size_ = 0;
  }

  // Per-thread clone of the formatter: pattern_formatter caches the time of the last line and is not
  // thread-safe. The lock is taken only the first time a thread logs or after a pattern change.
  struct ThreadFormatter {
    const NonblockingFileSink* owner = nullptr;
    uint64_t generation = ~uint64_t(0);
    std::unique_ptr<spdlog::formatter> formatter;
  };
  spdlog::formatter* FormatterForThisThread() {
    static thread_local ThreadFormatter* tls = nullptr;  // trivial: see "Known limits" above
    const uint64_t gen = formatter_generation_.load(std::memory_order_acquire);
    if (!tls) tls = new ThreadFormatter();
    if (tls->owner != this || tls->generation != gen || !tls->formatter) {
      std::lock_guard lock(formatter_mutex_);
      tls->formatter = formatter_->clone();
      tls->generation = formatter_generation_.load(std::memory_order_relaxed);
      tls->owner = this;
    }
    return tls->formatter.get();
  }

  NonblockingFileSinkOptions opts_;
  std::atomic<uint64_t> dropped_priority_{0};
  MpscByteRing ring_;

  std::mutex formatter_mutex_;
  std::unique_ptr<spdlog::formatter> formatter_;
  std::atomic<uint64_t> formatter_generation_{0};

  std::atomic<uint64_t> truncated_lines_{0};
  std::atomic<uint64_t> dropped_lines_{0};
  std::atomic<uint64_t> dropped_bytes_{0};
  std::atomic<bool> urgent_{false};
  std::atomic<bool> stop_{false};
  std::atomic<bool> file_busy_{false};

  std::FILE* file_ = nullptr;
  size_t file_size_ = 0;
  std::unique_ptr<char[]> batch_;
  std::unique_ptr<char[]> file_buffer_;

  bool thread_started_ = false;
#ifdef __SWITCH__
  Thread thread_{};
#else
  std::thread thread_;
#endif
};

// Unregisters the global before the sink is destroyed.
struct SinkDeleter {
  void operator()(NonblockingFileSink* s) const {
    NonblockingFileSink* expected = s;
    g_sink.compare_exchange_strong(expected, nullptr);
    delete s;
  }
};

}  // namespace

std::shared_ptr<spdlog::sinks::sink> CreateNonblockingFileSink(const NonblockingFileSinkOptions& opts, bool* async_started) {
  if (async_started) *async_started = false;
  if (g_sink.load(std::memory_order_acquire)) return nullptr;  // only one at a time
  std::shared_ptr<NonblockingFileSink> sink(new NonblockingFileSink(opts), SinkDeleter{});
  if (!sink->Open()) return nullptr;
  if (!sink->Start()) {
    if (!opts.session_reuse) return nullptr;
    sink->EnableSynchronousFallback();
    std::fputs("[diag:ERRORS] async writer unavailable; bounded synchronous session fallback\n", stderr);
  } else if (async_started) *async_started = !opts.synchronous;
  g_sink.store(sink.get(), std::memory_order_release);
  return sink;
}

void DrainNonblockingFileSink() {
  if (NonblockingFileSink* s = g_sink.load(std::memory_order_acquire)) s->DrainSync(false);
}

}  // namespace rex::log_nb

extern "C" long long RexLogReadCurrentFile(const char* path, unsigned long long offset, void* buf, size_t len,
                                          unsigned long long* size_out) {
  auto* s = rex::log_nb::g_sink.load(std::memory_order_acquire);
  if (!s) return -1;
  uint64_t size = 0;
  const int64_t got = s->ReadCurrentFile(path, offset, buf, len, &size);
  if (size_out && got >= 0) *size_out = size;
  return got;
}

extern "C" void RexLogEmergencyDrain(void) {
  if (auto* s = rex::log_nb::g_sink.load(std::memory_order_acquire)) s->DrainSync(true);
}
