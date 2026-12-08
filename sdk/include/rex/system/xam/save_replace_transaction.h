#pragma once
#include <filesystem>
#include <system_error>
#include <string>
#include <string_view>
#include <utility>
#include <vector>

// Same-volume, non-destructive staging for guest save replacement.
// The caller serializes operations and retains the recovery directory.
namespace rex::system::xam {
inline bool IsSafeSaveName(std::string_view name) {
  if (name.empty() || name == "." || name == "..") return false;
  for (unsigned char c : name) {
    if (c < 0x20 || c == 0x7f || c == '/' || c == 0x5c || c == ':' || c == '*' || c == '?' || c == '<' || c == '>' || c == '|' || c == 0x22) return false;
  }
  return name.back() != ' ' && name.back() != '.';
}
class SaveReplaceTransaction {
 public:
  SaveReplaceTransaction(std::filesystem::path package, std::filesystem::path header)
      : package_(std::move(package)), header_(std::move(header)), previous_(header_) {
    previous_ += ".v004-prev";
  }

  bool Stage(std::error_code& ec) {
    namespace fs = std::filesystem;
    ec.clear();
    if (!fs::is_directory(package_, ec) || ec) return false;
    const bool has_header = fs::exists(header_, ec);
    if (ec) return false;
    if (has_header && (!fs::is_regular_file(header_, ec) || ec)) return false;
    const bool has_previous = fs::exists(previous_, ec);
    if (ec || (has_previous && (!fs::is_regular_file(previous_, ec) || ec))) return false;
    // A sibling of the content-type directory, never visible in save enumeration.
    const auto root = package_.parent_path().parent_path() / "SaveRecovery";
    fs::create_directories(root, ec);
    if (ec) return false;
    for (unsigned n = 0; n < 10000; ++n) {
      recovery_ = root / (package_.filename().string() + "-" + std::to_string(n));
      if (fs::create_directory(recovery_, ec)) break;
      if (ec) return false;
      recovery_.clear();
    }
    if (recovery_.empty()) return false;
    // The marker distinguishes interrupted staging from retained old versions.
    if (!fs::create_directory(recovery_ / "pending", ec) || ec) return false;
    fs::rename(package_, recovery_ / "package", ec);
    if (ec) return false;
    package_staged_ = true;
    if (has_header) {
      fs::rename(header_, recovery_ / "header", ec);
      if (ec) {
        std::error_code rollback_ec;
        Restore(rollback_ec);
        return false;
      }
      header_staged_ = true;
    }
    if (has_previous) {
      fs::rename(previous_, recovery_ / "header-prev", ec);
      if (ec) {
        std::error_code rollback_ec;
        Restore(rollback_ec);
        return false;
      }
      previous_staged_ = true;
    }
    return true;
  }

  // Never overwrite a newly existing file or directory during rollback.
  // On a collision or I/O failure the old bytes remain in recovery_.
  bool Restore(std::error_code& ec) {
    namespace fs = std::filesystem;
    ec.clear();
    // Check both destinations before changing either.
    if (package_staged_ && (fs::exists(package_, ec) || ec)) return false;
    if (header_staged_ && (fs::exists(header_, ec) || ec)) return false;
    if (previous_staged_ && (fs::exists(previous_, ec) || ec)) return false;
    if (header_staged_) {
      fs::rename(recovery_ / "header", header_, ec);
      if (ec) return false;
      header_staged_ = false;
    }
    if (previous_staged_) {
      fs::rename(recovery_ / "header-prev", previous_, ec);
      if (ec) return false;
      previous_staged_ = false;
    }
    // Move the package last. An interruption before this rename still leaves
    // the package recoverable and does not expose a partially restored slot.
    if (package_staged_) {
      fs::rename(recovery_ / "package", package_, ec);
      if (ec) return false;
      package_staged_ = false;
    }
    return Finish(ec);
  }

  bool Finish(std::error_code& ec) {
    namespace fs = std::filesystem;
    ec.clear();
    fs::remove(recovery_ / "pending", ec);
    return !ec;
  }

  static bool PendingFor(const std::filesystem::path& package,
                         std::vector<std::filesystem::path>& result, std::error_code& ec) {
    namespace fs = std::filesystem;
    result.clear();
    ec.clear();
    const auto name = package.filename().string();
    if (!IsSafeSaveName(name)) return false;
    const auto root = package.parent_path().parent_path() / "SaveRecovery";
    if (!fs::exists(root, ec)) return !ec;
    if (ec || !fs::is_directory(root, ec) || ec) return false;
    const auto prefix = name + "-";
    for (fs::directory_iterator it(root, ec), end; !ec && it != end; it.increment(ec)) {
      const auto entry = it->path().filename().string();
      if (entry.compare(0, prefix.size(), prefix) != 0 || entry.size() == prefix.size()) continue;
      const auto suffix = entry.substr(prefix.size());
      if (suffix.size() > 4 || suffix.find_first_not_of("0123456789") != std::string::npos) continue;
      const auto marker = it->path() / "pending";
      if (!fs::exists(marker, ec)) { if (ec) return false; continue; }
      if (ec || !fs::is_directory(marker, ec) || ec) return false;
      result.push_back(it->path());
    }
    return !ec;
  }

  // Explicit guest deletion must not resurrect a pending old slot. Remove
  // only empty journal markers, never any of the retained payloads.
  static bool RetirePendingFor(const std::filesystem::path& package, std::error_code& ec) {
    std::vector<std::filesystem::path> pending;
    if (!PendingFor(package, pending, ec)) return false;
    for (const auto& path : pending) {
      std::filesystem::remove(path / "pending", ec);
      if (ec) return false;
    }
    return true;
  }

  // Called only for an absent save. Never resurrect a committed backup, pick
  // between ambiguous candidates, or overwrite any existing metadata.
  static bool RecoverMissing(const std::filesystem::path& package,
                             const std::filesystem::path& header,
                             std::error_code& ec) {
    namespace fs = std::filesystem;
    ec.clear();
    if (!IsSafeSaveName(package.filename().string()) || fs::exists(package, ec) || ec) return false;
    std::vector<fs::path> pending;
    if (!PendingFor(package, pending, ec)) return false;
    fs::path selected;
    for (const auto& path : pending) {
      if (!fs::exists(path / "package", ec)) { if (ec) return false; continue; }
      if (ec || !fs::is_directory(path / "package", ec) || ec || !selected.empty()) return false;
      selected = path;
    }
    if (selected.empty()) return false;
    SaveReplaceTransaction recovery(package, header);
    recovery.recovery_ = selected;
    recovery.package_staged_ = true;
    recovery.header_staged_ = fs::exists(selected / "header", ec);
    if (ec) return false;
    recovery.previous_staged_ = fs::exists(selected / "header-prev", ec);
    if (ec) return false;
    if (recovery.header_staged_ && (!fs::is_regular_file(selected / "header", ec) || ec)) return false;
    if (recovery.previous_staged_ && (!fs::is_regular_file(selected / "header-prev", ec) || ec)) return false;
    return recovery.Restore(ec);
  }

  const std::filesystem::path& recovery_path() const { return recovery_; }

 private:
  std::filesystem::path package_, header_, previous_, recovery_;
  bool package_staged_ = false, header_staged_ = false, previous_staged_ = false;
};
}  // namespace rex::system::xam
