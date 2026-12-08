// gtav - native renderer: every precompiled shader of a folder as one file with an index (<folder>.pack, made by
// tools/switch/deko3d_pack.py). A folder of thousands of files costs tens of milliseconds per open on the console's
// SD card.
#pragma once

#include <algorithm>
#include <atomic>
#include <cerrno>
#include <cstdint>
#include <cstdio>
#include <cstring>
#include <filesystem>
#include <mutex>
#include <new>
#include <string>
#include <string_view>
#include <unordered_map>
#include <unordered_set>
#include <utility>
#include <vector>
#if defined(__SWITCH__)
extern "C" {
#include <switch/crypto/sha256.h>
}
#endif

namespace gtav::native {

// Legacy BDK3 has a GLSL stage (0,3,4,5); DKSH program type uses a different enumeration.
// Validate the precompiled payload before handing it to the device.
inline uint32_t PackU32(const uint8_t* p) {
  return uint32_t(p[0]) | uint32_t(p[1]) << 8 | uint32_t(p[2]) << 16 | uint32_t(p[3]) << 24;
}
inline bool ValidPackedShader(const std::vector<uint8_t>& b, uint32_t* stage = nullptr) {
  if (b.size() < 16 || b.size() > (16u << 20) || std::memcmp(b.data(),"BDK3",4)) return false;
  const uint32_t st=PackU32(b.data()+4), gl=PackU32(b.data()+8), dk=PackU32(b.data()+12);
  const uint32_t type=st==0?0u:st==3?2u:st==4?1u:st==5?5u:~0u;
  if (type==~0u || !gl || dk<64 || uint64_t(16)+gl+dk!=b.size()) return false;
  const auto* d=b.data()+16+gl;
  if (std::memcmp(d,"DKSH",4) || PackU32(d+4)!=24 || PackU32(d+20)!=1) return false;
  const uint32_t control=PackU32(d+8), code=PackU32(d+12), off=PackU32(d+16);
  if (control<24 || !code || uint64_t(control)+code!=dk || off<24 || uint64_t(off)+24>control) return false;
  if (PackU32(d+off)!=type || PackU32(d+off+4)>=code) return false;
  if (stage) *stage=st;
  return true;
}

inline bool ValidNamedPackedShader(std::string_view name,const std::vector<uint8_t>& data){
  uint32_t stage=~0u;
  if(!ValidPackedShader(data,&stage))return false;
  if(name.starts_with("vs_"))return stage==0;
  if(name.starts_with("ps_"))return stage==4;
  return true;
}

// Body-only replacements must retain the complete original source declaration prefix.
inline bool SameShaderInterface(const std::vector<uint8_t>& a,const std::vector<uint8_t>& b) {
  uint32_t sa=0,sb=0;
  if(!ValidPackedShader(a,&sa)||!ValidPackedShader(b,&sb)||sa!=sb)return false;
  const std::string_view x(reinterpret_cast<const char*>(a.data()+16),PackU32(a.data()+8));
  const std::string_view y(reinterpret_cast<const char*>(b.data()+16),PackU32(b.data()+8));
  auto i=x.find("void main"),j=y.find("void main");
  return i!=std::string_view::npos&&j!=std::string_view::npos&&x.substr(0,i)==y.substr(0,j);
}

class ShaderPack {
 public:
  bool Open(const std::string& dir) { return OpenPath(dir + ".pack"); }
  bool OpenPath(const std::string& path) {
    std::lock_guard lock(mutex_);
    if (opened_) return file_ != nullptr && path_ == path;
    opened_ = true;
    path_ = path;
    file_ = std::fopen(path.c_str(), "rb");
    if (!file_) { rejected_ = errno != ENOENT; return false; }
    rejected_ = true;  // only cleared after the entire directory validates
    try {
    struct Entry {
      char name[44];
      uint32_t offset, size;
    };
    char magic[4];
    uint32_t count = 0;
    std::vector<Entry> entries;
    bool ok = std::fread(magic, 1, 4, file_) == 4 && std::memcmp(magic, "GDKP", 4) == 0 &&
              std::fread(&count, 4, 1, file_) == 1;
    long file_size = -1;
    if (ok && std::fseek(file_, 0, SEEK_END) == 0) file_size = std::ftell(file_);
    ok = ok && file_size >= 8 && count > 0 && count <= 100000 &&
         uint64_t(count) * sizeof(Entry) + 8 <= uint64_t(file_size) && std::fseek(file_, 8, SEEK_SET) == 0;
    if (ok) {
      entries.resize(count);
      ok = std::fread(entries.data(), sizeof(Entry), count, file_) == count;
    }
    if (!ok) {
      std::fclose(file_);
      file_ = nullptr;
      return false;
    }
    index_.reserve(count);
    const uint64_t table_end = 8 + uint64_t(count) * sizeof(Entry);
    std::vector<std::pair<uint64_t, uint64_t>> ranges;
    ranges.reserve(count);
    const auto reject = [&]() {
      index_.clear(); std::fclose(file_); file_ = nullptr; return false;
    };
    for (const Entry& e : entries) {
      const size_t len = strnlen(e.name, sizeof(e.name));
      if (!len || len == sizeof(e.name) || e.offset < table_end ||
          uint64_t(e.offset) + e.size > uint64_t(file_size))
        return reject();
      const std::string name(e.name, len);
      if (name.find_first_not_of("ABCDEFGHIJKLMNOPQRSTUVWXYZabcdefghijklmnopqrstuvwxyz0123456789_.-") != std::string::npos ||
          e.size > (16u << 20)) return reject();
      const bool marker = name.ends_with(".indirect");
      if ((marker && e.size != 0) || (!marker && (!name.ends_with(".spv") || e.size == 0)) ||
          !index_.emplace(name, std::make_pair(e.offset, e.size)).second)
        return reject();
      if (e.size) ranges.emplace_back(e.offset, uint64_t(e.offset) + e.size);
    }
    std::sort(ranges.begin(), ranges.end());
    for (size_t i = 1; i < ranges.size(); ++i)
      if (ranges[i].first < ranges[i-1].second) return reject();
    rejected_ = false;
    return true;
    } catch (const std::bad_alloc&) {
      index_.clear(); if(file_)std::fclose(file_); file_=nullptr; return false;
    }
  }
  bool Rejected() {
    std::lock_guard lock(mutex_);
    return rejected_;
  }
  bool Has(const std::string& name) {
    std::lock_guard lock(mutex_);
    return index_.count(name) != 0;
  }
  bool Read(const std::string& name, std::vector<uint8_t>* data) {
    if (!data) return false;
    data->clear();
    std::lock_guard lock(mutex_);
    auto it = index_.find(name);
    if (!file_ || it == index_.end() || !it->second.second) return false;
    try { data->resize(it->second.second); } catch (const std::bad_alloc&) { return false; }
    if (std::fseek(file_, long(it->second.first), SEEK_SET) == 0 &&
        std::fread(data->data(), 1, data->size(), file_) == data->size() && ValidNamedPackedShader(name,*data))
      return true;
    data->clear();
    return false;
  }
#if defined(__SWITCH__)
  std::string Fingerprint(){
    std::lock_guard lock(mutex_);
    if(!file_||std::fseek(file_,0,SEEK_SET)!=0)return "unavailable";
    Sha256Context ctx;sha256ContextCreate(&ctx);
    uint8_t buffer[16*1024],digest[32];size_t n;
    while((n=std::fread(buffer,1,sizeof(buffer),file_))!=0)sha256ContextUpdate(&ctx,buffer,n);
    if(std::ferror(file_)){std::clearerr(file_);return "unavailable";}
    sha256ContextGetHash(&ctx,digest);
    static constexpr char hex[]="0123456789abcdef";
    std::string out;out.reserve(64);
    for(auto v:digest){out+=hex[v>>4];out+=hex[v&15];}
    std::clearerr(file_);return out;
  }
#endif
  std::unordered_set<std::string> Names() {
    std::lock_guard lock(mutex_);
    std::unordered_set<std::string> names;
    for (const auto& [name, range] : index_) names.insert(name);
    return names;
  }

 private:
  std::mutex mutex_;
  bool opened_ = false;
  bool rejected_ = false;
  std::string path_;
  FILE* file_ = nullptr;
  std::unordered_map<std::string, std::pair<uint32_t, uint32_t>> index_;
};
inline ShaderPack g_shader_pack;
inline ShaderPack g_shader_overlay;
inline std::atomic<bool> g_shader_overlay_active{false};

// Startup-only opt-in. An overlay must be a strict subset of existing shader names and
// stages, with no indirect markers. Validate every replacement before activating any.
inline bool ConfigureShaderOverlay(const std::string& dir, const std::string& path) {
  if (path.empty()) return !g_shader_overlay_active.load(std::memory_order_acquire);
  if (!g_shader_pack.Open(dir) || !g_shader_overlay.OpenPath(path)) return false;
  for (const auto& name : g_shader_overlay.Names()) {
    std::vector<uint8_t> original, replacement;
    uint32_t before=~0u, after=~0u;
    if (!name.ends_with(".spv") || !g_shader_pack.Read(name,&original) ||
        !g_shader_overlay.Read(name,&replacement) || !ValidPackedShader(original,&before) ||
        !ValidPackedShader(replacement,&after) || before!=after || !SameShaderInterface(original,replacement)) return false;
  }
  g_shader_overlay_active.store(true,std::memory_order_release);
  return true;
}

inline bool ReadShaderFile(const std::string& dir, const std::string& name, std::vector<uint8_t>* data) {
  if (!data) return false;
  data->clear();
  if (g_shader_pack.Open(dir)) {
    if (g_shader_overlay_active.load(std::memory_order_acquire) && g_shader_overlay.Has(name))
      return g_shader_overlay.Read(name, data);
    return g_shader_pack.Read(name, data);
  }
  if (g_shader_pack.Rejected()) return false;
  FILE* f = std::fopen((dir + "/" + name).c_str(), "rb");
  if (!f) return false;
  long n=std::fseek(f,0,SEEK_END)==0?std::ftell(f):-1;
  if(n<=0||n>(16L<<20)||std::fseek(f,0,SEEK_SET)!=0){std::fclose(f);return false;}
  try {data->resize(size_t(n));} catch(const std::bad_alloc&){std::fclose(f);return false;}
  const bool read = !data->empty() && std::fread(data->data(), 1, data->size(), f) == data->size();
  std::fclose(f);
  if (!read) data->clear();
  return read;
}

inline bool ShaderFileExists(const std::string& dir, const std::string& name) {
  if (g_shader_pack.Open(dir)) return g_shader_pack.Has(name);
  if (g_shader_pack.Rejected()) return false;
  std::error_code ec;
  return std::filesystem::exists(dir + "/" + name, ec);
}

}  // namespace gtav::native
