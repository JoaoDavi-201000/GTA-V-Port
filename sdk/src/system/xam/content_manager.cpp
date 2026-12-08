/**
 ******************************************************************************
 * Xenia : Xbox 360 Emulator Research Project                                 *
 ******************************************************************************
 * Copyright 2020 Ben Vanik. All rights reserved.                             *
 * Released under the BSD license - see LICENSE in the root for more details. *
 ******************************************************************************
 *
 * @modified    Tom Clay, 2026 - Adapted for ReXGlue runtime
 */

#include <array>
#include <cstring>
#include <queue>
#include <string>

#include <fmt/format.h>

#include <rex/cvar.h>
#include <rex/filesystem.h>
#include <rex/filesystem/devices/host_path_device.h>
#include <rex/filesystem/devices/stfs_container_device.h>
#include <rex/logging.h>
#include <rex/string.h>
#include <rex/string/utf8.h>
#include <rex/system/kernel_state.h>
#include <rex/system/xam/content_device.h>
#include <rex/system/xam/content_manager.h>
#include <rex/system/xam/save_replace_transaction.h>
#include <rex/system/xam/save_file_publish.h>
#include <rex/system/xfile.h>
#include <rex/system/xobject.h>

/*
 * Readable copy of the saves and a trace of what happens to them.
 *
 * All of the game's saves go through here: XamContentCreate opens a container, the game writes inside it
 * as if it were a drive (SAV:, for example) and XamContentClose closes it. Where they end up is opaque
 * (content_root/xuid/title/type/name), so the player cannot see the saves and, when one comes out
 * "damaged", there is no way to tell whether the failure was in writing or in reading.
 *
 * Two additions:
 *   - A "[save]" trace in the log: every create, open and close, with the real path and the files
 *     inside with their sizes. A 0-byte save, or one that never gets written, shows at a glance.
 *   - content_backup_root: if it is not empty, when a container is closed it is copied whole to
 *     <content_backup_root>/<profile>/current, and whatever was there before moves to <profile>/previous.
 *     Besides giving readable copies of the saves, sorted by profile, it always keeps a previous
 *     version to recover a profile that got corrupted.
 */
REXCVAR_DEFINE_STRING(content_backup_root, "", "Kernel",
                      "Folder where a copy of each save is left, with one subfolder per profile. "
                      "Empty = nothing is copied");

/*
 * Downloadable content (Xbox 360 Marketplace packages, content type 00000002).
 *
 * The game enumerates Marketplace content with XContentCreateEnumerator, opens each package with
 * XContentCreate under a root such as "DLC0" and reads DLC0:\AutoLoad.ini, its packages and movies.
 * Packages live in the shared (xuid 0) part of the content root:
 *   <content_root>/0000000000000000/<title>/00000002/<package>/            extracted tree (preferred)
 *   <content_root>/0000000000000000/<title>/00000002/<package>              raw STFS file (CON/LIVE/PIRS)
 *   <content_root>/0000000000000000/<title>/Headers/00000002/<package>.header   optional metadata
 * tools/stfs_extract.py and the installer write the extracted form; a raw package is mounted through
 * the STFS container reader. See docs/dlc.md.
 */
REXCVAR_DEFINE_STRING(content_marketplace_root, "", "Kernel",
                      "Read-only folder that replaces the user data folder for Marketplace content (DLC) only. "
                      "Same layout (0000000000000000/<title>/...). The installed NSP sets romfs:/masseffect. "
                      "Empty = the user data folder");
REXCVAR_DEFINE_BOOL(dlc_enable, false, "Kernel",
                    "List and mount downloadable content (Marketplace packages) from the content root. "
                    "Off = the game sees no DLC, as before");
REXCVAR_DEFINE_UINT32(dlc_license_mask, 0xFFFFFFFF, "Kernel",
                      "License mask reported when a DLC package is opened and its .header stores none");

namespace rex {
namespace system {
namespace xam {

static const char* kThumbnailFileName = "__thumbnail.png";

static const char* kGameUserContentDirName = "profile";

static const char* kGameContentHeaderDirName = "Headers";

static int content_device_id_ = 0;

namespace {

// A folder name the SD accepts, derived from the one the player sees.
std::string SafeName(const std::string_view original) {
  std::string clean;
  for (const char c : original) {
    const unsigned char u = static_cast<unsigned char>(c);
    if (u < 0x20 || u == 0x7F) {
      continue;
    }
    // 0x5C is the backslash.
    if (c == '/' || c == ':' || c == '*' || c == '?' || c == '"' || c == '<' || c == '>' ||
        c == '|' || u == 0x5C) {
      continue;
    }
    clean.push_back(c);
  }
  while (!clean.empty() && (clean.back() == ' ' || clean.back() == '.')) {
    clean.pop_back();
  }
  return clean.empty() ? std::string("no_name") : clean;
}

// What is inside a container, for the log. It is the line that says whether the save has data or not.
std::string ThatHasInside(const std::filesystem::path& folder) {
  std::string text;
  uint64_t total = 0;
  uint32_t how_many = 0;
  for (const auto& f : rex::filesystem::ListFiles(folder)) {
    if (f.type != rex::filesystem::FileInfo::Type::kFile) {
      continue;
    }
    if (!text.empty()) {
      text += ", ";
    }
    text += fmt::format("{} ({} B)", rex::path_to_utf8(f.name), f.total_size);
    total += f.total_size;
    ++how_many;
  }
  if (how_many == 0) {
    return "EMPTY";
  }
  return fmt::format("{} file(s), {} B: {}", how_many, total, text);
}

bool CopyFile(const std::filesystem::path& source, const std::filesystem::path& target) {
  FILE* entry = rex::filesystem::OpenFile(source, "rb");
  if (!entry) {
    return false;
  }
  FILE* output = rex::filesystem::OpenFile(target, "wb");
  if (!output) {
    fclose(entry);
    return false;
  }
  std::vector<uint8_t> buffer(64 * 1024);
  bool ok = true;
  while (true) {
    const size_t read = fread(buffer.data(), 1, buffer.size(), entry);
    if (read == 0) {
      break;
    }
    if (fwrite(buffer.data(), 1, read, output) != read) {
      ok = false;
      break;
    }
  }
  if (ferror(entry)) {
    ok = false;
  }
  fclose(entry);
  if (fclose(output) != 0) {
    ok = false;
  }
  return ok;
}

// Saves are small, so copying them by hand is cheaper than fighting std::filesystem on Horizon.
bool CopyFolder(const std::filesystem::path& source, const std::filesystem::path& target,
                   uint32_t& files) {
  std::error_code ec;
  std::filesystem::create_directories(target, ec);
  bool ok = true;
  for (const auto& f : rex::filesystem::ListFiles(source)) {
    if (f.type == rex::filesystem::FileInfo::Type::kDirectory) {
      ok = CopyFolder(source / f.name, target / f.name, files) && ok;
      continue;
    }
    if (CopyFile(source / f.name, target / f.name)) {
      ++files;
    } else {
      ok = false;
    }
  }
  return ok;
}

// The readable copy: <content_backup_root>/<profile>/current, and the previous one to <profile>/previous.
void CopyForTheUser(const std::string_view name, const std::filesystem::path& source) {
  const std::string root = REXCVAR_GET(content_backup_root);
  if (root.empty()) {
    return;
  }
  const std::string profile = SafeName(name);
  const std::filesystem::path base = std::filesystem::path(root) / profile;
  const std::filesystem::path actual = base / "current";
  const std::filesystem::path previous = base / "previous";

  std::error_code ec;
  if (std::filesystem::exists(actual, ec)) {
    std::filesystem::remove_all(previous, ec);
    ec.clear();
    std::filesystem::rename(actual, previous, ec);
    if (ec) {
      // If renaming is not allowed, copy and delete: what matters is not losing the previous version.
      uint32_t n = 0;
      CopyFolder(actual, previous, n);
      std::filesystem::remove_all(actual, ec);
      ec.clear();
    }
  }

  uint32_t files = 0;
  const bool ok = CopyFolder(source, actual, files);
  if (ok) {
    REXSYS_INFO("[save] copy of '{}': {} file(s) in {}", profile, files,
                rex::path_to_utf8(actual));
  } else {
    REXSYS_WARN("[save] the copy of '{}' failed halfway ({} file(s) in {})", profile,
                files, rex::path_to_utf8(actual));
  }
}

bool IsMarketplace(XContentType type) {
  return type == XContentType::kMarketplaceContent;
}

// True when the file starts with an STFS package magic (CON / LIVE / PIRS).
bool IsStfsPackageFile(const std::filesystem::path& path) {
  FILE* f = rex::filesystem::OpenFile(path, "rb");
  if (!f) {
    return false;
  }
  uint8_t magic[4] = {};
  const bool read = fread(magic, 1, sizeof(magic), f) == sizeof(magic);
  fclose(f);
  if (!read) {
    return false;
  }
  return std::memcmp(magic, "CON ", 4) == 0 || std::memcmp(magic, "LIVE", 4) == 0 ||
         std::memcmp(magic, "PIRS", 4) == 0;
}

}  // namespace

ContentPackage::ContentPackage(KernelState* kernel_state, const std::string_view root_name,
                               const XCONTENT_AGGREGATE_DATA& data,
                               const std::filesystem::path& package_path)
    : kernel_state_(kernel_state), root_name_(root_name), package_path_(package_path), license_(0) {
  device_path_ = fmt::format("\\Device\\Content\\{0}\\", ++content_device_id_);
  content_data_ = data;

  auto fs = kernel_state_->file_system();
  std::error_code ec;
  if (std::filesystem::is_regular_file(package_path, ec)) {
    if (data.content_type == XContentType::kSavedGame) return;
    // A raw STFS package (only Marketplace content gets here, see ListContent): read-only mount.
    auto device = std::make_unique<rex::filesystem::StfsContainerDevice>(device_path_, package_path);
    if (!device->Initialize()) {
      REXSYS_ERROR("[dlc] could not read the STFS package {}", rex::path_to_utf8(package_path));
      return;
    }
    device_registered_ = fs->RegisterDevice(std::move(device));
  } else {
    auto device = std::make_unique<rex::filesystem::HostPathDevice>(
        device_path_, package_path, false, /*allow_share_delete=*/true);
    if (!device->Initialize()) {
      REXSYS_ERROR("[save] failed to initialize content device {}", rex::path_to_utf8(package_path));
      return;
    }
    device_registered_ = fs->RegisterDevice(std::move(device));
  }
  if (!device_registered_) return;
  std::string existing;
  if (fs->FindSymbolicLink(root_name_ + ":", existing)) {
    REXSYS_ERROR("[save] content root already mounted: {}", root_name_);
    return;
  }
  mounted_ = fs->RegisterSymbolicLink(root_name_ + ":", device_path_);
}

ContentPackage::~ContentPackage() {
  auto fs = kernel_state_->file_system();
  if (mounted_) fs->UnregisterSymbolicLink(root_name_ + ":");
  if (device_registered_) fs->UnregisterDevice(device_path_);
}

void ContentPackage::LoadPackageLicenseMask(const std::filesystem::path header_path) {
  std::error_code ec;
  const auto file_size = std::filesystem::file_size(header_path, ec);
  if (ec || file_size < sizeof(XCONTENT_AGGREGATE_DATA) + sizeof(license_)) return;
  auto file = rex::filesystem::OpenFile(header_path, "rb");
  if (!file) return;
  uint32_t candidate = 0;
  const bool ok = fseek(file, sizeof(XCONTENT_AGGREGATE_DATA), SEEK_SET) == 0 &&
                  fread(&candidate, 1, sizeof(candidate), file) == sizeof(candidate);
  const bool closed = fclose(file) == 0;
  if (ok && closed) license_ = candidate;
}

ContentManager::ContentManager(KernelState* kernel_state, const std::filesystem::path& root_path)
    : kernel_state_(kernel_state), root_path_(root_path) {}

ContentManager::~ContentManager() = default;

namespace {
// Marketplace content (DLC, normally under xuid 0000000000000000) may live in its own read-only folder
// (content_marketplace_root); saves and everything else stay in the user data folder.
const std::filesystem::path& ContentRoot(const std::filesystem::path& user_root, XContentType content_type) {
  static const std::filesystem::path marketplace_root = [] {
    const std::string configured = REXCVAR_GET(content_marketplace_root);
    return configured.empty() ? std::filesystem::path() : rex::to_path(configured);
  }();
  if (content_type == XContentType::kMarketplaceContent && !marketplace_root.empty()) {
    return marketplace_root;
  }
  return user_root;
}
}  // namespace

std::filesystem::path ContentManager::ResolvePackageRoot(uint64_t xuid, XContentType content_type,
                                                         uint32_t title_id) {
  if (title_id == kCurrentlyRunningTitleId) {
    title_id = kernel_state_->title_id();
  }
  auto xuid_str = fmt::format("{:016X}", xuid);
  auto title_id_str = fmt::format("{:08X}", title_id);
  auto content_type_str = fmt::format("{:08X}", uint32_t(content_type));

  // Package root path:
  // content_root/xuid/title_id/content_type/
  return ContentRoot(root_path_, content_type) / xuid_str / title_id_str / content_type_str;
}

std::filesystem::path ContentManager::ResolvePackagePath(uint64_t xuid,
                                                         const XCONTENT_AGGREGATE_DATA& data) {
  uint64_t used_xuid = (data.xuid != uint64_t(-1) && data.xuid != 0) ? uint64_t(data.xuid) : xuid;

  // DLCs are stored in common directory
  if (data.content_type == XContentType::kMarketplaceContent) {
    used_xuid = 0;
  }

  // Content path:
  // content_root/xuid/title_id/content_type/data_file_name/
  auto package_root = ResolvePackageRoot(used_xuid, data.content_type, data.title_id);
  return package_root / rex::to_path(data.file_name());
}

std::filesystem::path ContentManager::ResolvePackageHeaderPath(const std::string_view file_name,
                                                               uint64_t xuid, uint32_t title_id,
                                                               XContentType content_type) const {
  if (title_id == kCurrentlyRunningTitleId) {
    title_id = kernel_state_->title_id();
  }

  if (content_type == XContentType::kMarketplaceContent) {
    xuid = 0;
  }

  auto xuid_str = fmt::format("{:016X}", xuid);
  auto title_id_str = fmt::format("{:08X}", title_id);
  auto content_type_str = fmt::format("{:08X}", uint32_t(content_type));
  std::string final_name = std::string(file_name) + ".header";

  // Header root path:
  // content_root/xuid/title_id/Headers/content_type/filename.header
  return ContentRoot(root_path_, content_type) / xuid_str / title_id_str / kGameContentHeaderDirName /
         content_type_str / final_name;
}

std::vector<XCONTENT_AGGREGATE_DATA> ContentManager::ListContent(uint32_t device_id, uint64_t xuid,
                                                                 XContentType content_type,
                                                                 uint32_t title_id) {
  std::vector<XCONTENT_AGGREGATE_DATA> result;
  auto global_lock = global_critical_region_.Acquire();

  if (title_id == kCurrentlyRunningTitleId) {
    title_id = kernel_state_->title_id();
  }

  const bool marketplace = IsMarketplace(content_type);
  if (marketplace && !REXCVAR_GET(dlc_enable)) {
    static bool said = false;
    if (!said) {
      said = true;
      REXSYS_INFO("[dlc] the game asked for downloadable content; dlc_enable is off, reporting none");
    }
    return result;
  }

  // Search path:
  // content_root/xuid/title_id/type_name/*
  auto package_root = ResolvePackageRoot(xuid, content_type, title_id);
  if (content_type == XContentType::kSavedGame) {
    // Only pending transactions for slots with no destination are eligible.
    const auto recovery_root = package_root.parent_path() / "SaveRecovery";
    std::error_code ec;
    for (std::filesystem::directory_iterator it(recovery_root, ec), end; !ec && it != end; it.increment(ec)) {
      std::error_code pending_ec;
      if (!std::filesystem::is_directory(it->path() / "pending", pending_ec) || pending_ec) continue;
      const auto entry = rex::path_to_utf8(it->path().filename());
      const auto split = entry.rfind('-');
      if (split == std::string::npos) continue;
      const auto name = entry.substr(0, split);
      if (!IsSafeSaveName(name)) continue;
      std::error_code restore_ec;
      if (SaveReplaceTransaction::RecoverMissing(package_root / rex::to_path(name),
              ResolvePackageHeaderPath(name, xuid, title_id, content_type), restore_ec))
        REXSYS_WARN("[save] recovered interrupted replacement '{}'", name);
    }
  }
  auto file_infos = rex::filesystem::ListFiles(package_root);
  for (const auto& file_info : file_infos) {
    if (file_info.type != rex::filesystem::FileInfo::Type::kDirectory) {
      // Saves are directories only. DLC may also be a raw STFS package file.
      if (!marketplace || !IsStfsPackageFile(package_root / file_info.name)) {
        continue;
      }
      XCONTENT_AGGREGATE_DATA content_data{};
      if (ReadContentHeaderFile(rex::path_to_utf8(file_info.name), xuid, title_id, content_type,
                                content_data) != X_ERROR_SUCCESS) {
        content_data.device_id = device_id;
        content_data.content_type = content_type;
        content_data.set_file_name(rex::path_to_utf8(file_info.name));
        content_data.title_id = title_id;
        content_data.xuid = xuid;
        auto header =
            rex::filesystem::StfsContainerDevice::ReadPackageHeader(package_root / file_info.name);
        std::u16string name;
        if (header) {
          name = header->metadata.display_name(rex::system::XLanguage::kEnglish);
        }
        content_data.set_display_name(name.empty() ? rex::path_to_utf16(file_info.name) : name);
      }
      result.emplace_back(std::move(content_data));
      continue;
    }

    XCONTENT_AGGREGATE_DATA content_data{};
    // ReadContentHeaderFile returns Win32 codes; XSUCCEEDED treats X_ERROR_FILE_NOT_FOUND (2) as
    // success, which left content_data uninitialized for packages without a header file.
    if (ReadContentHeaderFile(rex::path_to_utf8(file_info.name), xuid, title_id, content_type,
                              content_data) == X_ERROR_SUCCESS) {
      result.emplace_back(std::move(content_data));
    } else {
      content_data.device_id = device_id;
      content_data.content_type = content_type;
      content_data.set_display_name(rex::path_to_utf16(file_info.name));
      content_data.set_file_name(rex::path_to_utf8(file_info.name));
      content_data.title_id = title_id;
      content_data.xuid = xuid;
      result.emplace_back(std::move(content_data));
    }
  }

  // What the game sees when it asks for the list of saves. If a profile that exists on disk does not show
  // up here, the problem is the enumeration; if it shows up and is then reported as damaged, the problem
  // is its contents.
  const char* tag = marketplace ? "[dlc]" : "[save]";
  REXSYS_INFO("{} list type {:08X} in {}: {} entry(ies)", tag, uint32_t(content_type),
              rex::path_to_utf8(package_root), result.size());
  for (const auto& entry : result) {
    REXSYS_INFO("{}   '{}' (displayed as '{}')", tag, entry.file_name(),
                rex::string::to_utf8(entry.display_name()));
  }

  return result;
}

std::unique_ptr<ContentPackage> ContentManager::ResolvePackage(
    const std::string_view root_name, uint64_t xuid, const XCONTENT_AGGREGATE_DATA& data) {
  auto package_path = ResolvePackagePath(xuid, data);
  std::error_code ec;
  if (!std::filesystem::exists(package_path, ec) || ec) {
    return nullptr;
  }
  auto package = std::make_unique<ContentPackage>(kernel_state_, root_name, data, package_path);
  if (!package->mounted()) return nullptr;
  return package;
}

bool ContentManager::ContentExists(uint64_t xuid, const XCONTENT_AGGREGATE_DATA& data) {
  auto global_lock = global_critical_region_.Acquire();
  const bool save = data.content_type == XContentType::kSavedGame;
  if (save && !IsSafeSaveName(data.file_name())) return false;
  auto path = ResolvePackagePath(xuid, data);
  std::error_code ec;
  if (std::filesystem::exists(path, ec)) return !ec;
  if (ec || !save) return false;
  const uint64_t used_xuid =
      (data.xuid != uint64_t(-1) && data.xuid != 0) ? uint64_t(data.xuid) : xuid;
  if (SaveReplaceTransaction::RecoverMissing(path,
          ResolvePackageHeaderPath(data.file_name(), used_xuid, data.title_id, data.content_type), ec)) {
    REXSYS_WARN("[save] recovered interrupted replacement '{}'", data.file_name());
    return true;
  }
  return false;
}

X_RESULT ContentManager::WriteContentHeaderFile(uint64_t xuid, XCONTENT_AGGREGATE_DATA data,
                                                uint32_t license_mask) {
  auto global_lock = global_critical_region_.Acquire();
  if (data.content_type == XContentType::kSavedGame && !IsSafeSaveName(data.file_name()))
    return X_ERROR_INVALID_PARAMETER;
  if (data.title_id == uint32_t(-1)) {
    data.title_id = kernel_state_->title_id();
  }
  if (data.xuid == uint64_t(-1)) {
    data.xuid = xuid;
  }
  uint64_t used_xuid = (data.xuid != uint64_t(-1) && data.xuid != 0) ? uint64_t(data.xuid) : xuid;

  auto header_path =
      ResolvePackageHeaderPath(data.file_name(), used_xuid, data.title_id, data.content_type);
  auto parent_path = header_path.parent_path();

  std::error_code parent_ec;
  if (!std::filesystem::exists(parent_path, parent_ec)) {
    if (parent_ec || !std::filesystem::create_directories(parent_path, parent_ec)) {
      return X_ERROR_ACCESS_DENIED;
    }
  }

  // Write beside the existing header; a failed write must not truncate it.
  auto temporary = header_path;
  temporary += ".v004-tmp";
  auto file = rex::filesystem::OpenFile(temporary, "wb");
  if (!file) {
    return X_ERROR_FILE_NOT_FOUND;
  }
  bool ok = fwrite(&data, 1, sizeof(XCONTENT_AGGREGATE_DATA), file) == sizeof(XCONTENT_AGGREGATE_DATA);
  if (license_mask != 0) {
    ok = (fwrite(&license_mask, 1, sizeof(license_mask), file) == sizeof(license_mask)) && ok;
  }
  ok = (fflush(file) == 0) && ok;
  ok = (fclose(file) == 0) && ok;
  std::error_code ec;
  if (ok) {
    auto handle = rex::filesystem::FileHandle::OpenExisting(
        temporary, rex::filesystem::FileAccess::kGenericWrite);
    ok = handle && handle->Flush();
  }
  if (ok) ok = PublishSaveFile(temporary, header_path, ec);
  if (!ok) {
    REXSYS_ERROR("[save] header write/publish failed for {}: {}", rex::path_to_utf8(header_path), ec.message());
    std::filesystem::remove(temporary, ec);
    return X_ERROR_FUNCTION_FAILED;
  }
  REXSYS_INFO("[save] header of '{}' written in {}", data.file_name(), rex::path_to_utf8(header_path));
  return X_ERROR_SUCCESS;
}

X_RESULT ContentManager::ReadContentHeaderFile(const std::string_view file_name, uint64_t xuid,
                                               uint32_t title_id, XContentType content_type,
                                               XCONTENT_AGGREGATE_DATA& data) const {
  const auto header_file_path = ResolvePackageHeaderPath(file_name, xuid, title_id, content_type);
  constexpr uint32_t header_size = sizeof(XCONTENT_AGGREGATE_DATA);
  const bool saved_game = content_type == XContentType::kSavedGame;
  if (saved_game && !IsSafeSaveName(file_name)) return X_ERROR_INVALID_PARAMETER;
  const uint32_t expected_title = title_id == kCurrentlyRunningTitleId ? kernel_state_->title_id() : title_id;
  const bool ok = ReadPublishedSaveFile(header_file_path, saved_game, [&](const auto& path) {
    std::error_code ec;
    if (!std::filesystem::is_regular_file(path, ec) || ec ||
        std::filesystem::file_size(path, ec) < header_size || ec) return false;
    auto file = rex::filesystem::OpenFile(path, "rb");
    if (!file) return false;
    XCONTENT_AGGREGATE_DATA candidate{};
    const bool read_ok = fread(&candidate, 1, header_size, file) == header_size;
    const bool close_ok = fclose(file) == 0;
    if (!read_ok || !close_ok) return false;
    // Never accept metadata for a different save slot or type.
    if (saved_game && (candidate.file_name() != file_name || candidate.content_type != content_type ||
                       (candidate.title_id != expected_title && candidate.title_id != kCurrentlyRunningTitleId) ||
                       (candidate.xuid != 0 && candidate.xuid != uint64_t(-1) && candidate.xuid != xuid)))
      return false;
    data = candidate;
    if (path != header_file_path)
      REXSYS_WARN("[save] recovered header metadata from {}", rex::path_to_utf8(path));
    return true;
  });
  return ok ? X_ERROR_SUCCESS : X_ERROR_FILE_NOT_FOUND;
}

X_RESULT ContentManager::CreateContent(const std::string_view root_name, uint64_t xuid,
                                       const XCONTENT_AGGREGATE_DATA& data) {
  if (data.content_type == XContentType::kSavedGame && !IsSafeSaveName(data.file_name()))
    return X_ERROR_INVALID_PARAMETER;
  auto global_lock = global_critical_region_.Acquire();
  if (open_packages_.count(string::string_key_case(root_name))) return X_ERROR_ALREADY_EXISTS;

  auto package_path = ResolvePackagePath(xuid, data);
  REXSYS_INFO("[save] create '{}' (root {}) in {}", data.file_name(), root_name,
              rex::path_to_utf8(package_path));
  std::error_code create_ec;
  if (std::filesystem::exists(package_path, create_ec)) {
    REXSYS_WARN("[save] create '{}': it already existed, returning ALREADY_EXISTS", data.file_name());
    return X_ERROR_ALREADY_EXISTS;
  }
  if (create_ec || !std::filesystem::create_directories(package_path, create_ec)) {
    REXSYS_ERROR("[save] create '{}': could NOT create {}", data.file_name(),
                 rex::path_to_utf8(package_path));
    return X_ERROR_ACCESS_DENIED;
  }
  auto package = ResolvePackage(root_name, xuid, data);
  if (!package) {
    std::error_code ec;
    std::filesystem::remove(package_path, ec);  // only a newly created empty directory
    return X_ERROR_ACCESS_DENIED;
  }
  const auto header_result = WriteContentHeaderFile(xuid, data);
  if (header_result != X_ERROR_SUCCESS) {
    package.reset();
    std::error_code ec;
    std::filesystem::remove(package_path, ec);  // never recursively delete save data
    return header_result;
  }

  open_packages_.insert({string::string_key_case::create(root_name), package.release()});
  return X_ERROR_SUCCESS;
}

X_RESULT ContentManager::ReplaceSavedContent(const std::string_view root_name, uint64_t xuid,
                                             const XCONTENT_AGGREGATE_DATA& data) {
  if (data.content_type == XContentType::kSavedGame && !IsSafeSaveName(data.file_name()))
    return X_ERROR_INVALID_PARAMETER;
  auto global_lock = global_critical_region_.Acquire();
  if (data.content_type != XContentType::kSavedGame) return X_ERROR_INVALID_PARAMETER;
  const auto package_path = ResolvePackagePath(xuid, data);
  const auto root_it = open_packages_.find(string::string_key_case(root_name));
  if (root_it != open_packages_.end()) {
    const auto close_result = CloseContent(root_name);
    if (close_result != X_ERROR_SUCCESS) return close_result;
  }
  for (const auto& entry : open_packages_) {
    if (entry.second->package_path() == package_path) return X_ERROR_ACCESS_DENIED;
  }
  const uint64_t used_xuid =
      (data.xuid != uint64_t(-1) && data.xuid != 0) ? uint64_t(data.xuid) : xuid;
  const auto header_path =
      ResolvePackageHeaderPath(data.file_name(), used_xuid, data.title_id, data.content_type);
  SaveReplaceTransaction transaction(package_path, header_path);
  std::error_code ec;
  if (!transaction.Stage(ec)) {
    REXSYS_ERROR("[save] replacement staging failed: {} recovery={}", ec.message(),
                 rex::path_to_utf8(transaction.recovery_path()));
    return X_ERROR_ACCESS_DENIED;
  }
  const auto result = CreateContent(root_name, xuid, data);
  if (result != X_ERROR_SUCCESS) {
    if (!transaction.Restore(ec)) {
      REXSYS_ERROR("[save] replacement rollback blocked: {} recovery={}", ec.message(),
                   rex::path_to_utf8(transaction.recovery_path()));
    }
    return result;
  }
  REXSYS_INFO("[save] prior version retained (replacement pending until payload close) at {}",
              rex::path_to_utf8(transaction.recovery_path()));
  return X_ERROR_SUCCESS;
}

X_RESULT ContentManager::OpenContent(const std::string_view root_name, uint64_t xuid,
                                     const XCONTENT_AGGREGATE_DATA& data,
                                     uint32_t& content_license) {
  if (data.content_type == XContentType::kSavedGame && !IsSafeSaveName(data.file_name()))
    return X_ERROR_INVALID_PARAMETER;
  auto global_lock = global_critical_region_.Acquire();
  if (open_packages_.count(string::string_key_case(root_name))) return X_ERROR_ALREADY_EXISTS;

  auto package_path = ResolvePackagePath(xuid, data);
  std::error_code open_ec;
  if ((!std::filesystem::exists(package_path, open_ec) || open_ec) &&
      !ContentExists(xuid, data)) {
    REXSYS_WARN("[save] open '{}': {} does not exist", data.file_name(),
                rex::path_to_utf8(package_path));
    return X_ERROR_FILE_NOT_FOUND;
  }
  // What the game will find inside. If this says EMPTY and the profile is then reported as damaged, the
  // failure was in saving; if it lists the files with their sizes, the failure is in reading them or in
  // the contents themselves.
  const bool marketplace = IsMarketplace(data.content_type);
  if (!marketplace) {
    REXSYS_INFO("[save] open '{}' (root {}) in {} -> {}", data.file_name(), root_name,
                rex::path_to_utf8(package_path), ThatHasInside(package_path));
  }
  auto package = ResolvePackage(root_name, xuid, data);
  if (!package) return X_ERROR_ACCESS_DENIED;
  const uint64_t used_xuid =
      (data.xuid != uint64_t(-1) && data.xuid != 0) ? uint64_t(data.xuid) : xuid;
  package->LoadPackageLicenseMask(ResolvePackageHeaderPath(
      data.file_name(), used_xuid, data.title_id, data.content_type));
  content_license = package->GetPackageLicense();
  if (marketplace) {
    if (content_license == 0) {
      content_license = REXCVAR_GET(dlc_license_mask);
    }
    std::error_code ec;
    const bool raw = std::filesystem::is_regular_file(package_path, ec);
    auto* autoload = kernel_state_->file_system()->ResolvePath(std::string(root_name) +
                                                               ":\\AutoLoad.ini");
    REXSYS_INFO("[dlc] mount '{}' ('{}') as {}: from {} ({}), AutoLoad.ini {}, license {:08X}",
                data.file_name(), rex::string::to_utf8(data.display_name()), root_name,
                rex::path_to_utf8(package_path), raw ? "STFS package" : "extracted folder",
                autoload ? "found" : "MISSING", content_license);
  }

  open_packages_.insert({string::string_key_case::create(root_name), package.release()});
  return X_ERROR_SUCCESS;
}

X_RESULT ContentManager::CloseContent(const std::string_view root_name) {
  auto global_lock = global_critical_region_.Acquire();
  ContentPackage* package = nullptr;
  {
    // Some games use different casing between Create and Close (e.g. "save" vs "SAVE")
    auto it = open_packages_.find(string::string_key_case(root_name));
    if (it == open_packages_.end()) {
      return X_ERROR_FILE_NOT_FOUND;
    }
    const auto flush_result = FlushContent(root_name);
    if (flush_result != X_ERROR_SUCCESS) return flush_result;
    if (it->second->GetPackageContentData().content_type == XContentType::kSavedGame) {
      const auto& path = it->second->package_path();
      std::error_code ec;
      std::vector<std::filesystem::path> pending;
      if (!SaveReplaceTransaction::PendingFor(path, pending, ec)) return X_ERROR_ACCESS_DENIED;
      if (!pending.empty()) {
        bool nonempty_payload = false;
        for (std::filesystem::recursive_directory_iterator fi(path, ec), end; !ec && fi != end; fi.increment(ec)) {
          if (!fi->is_regular_file(ec)) { if (ec) break; continue; }
          const auto name = rex::path_to_utf8(fi->path().filename());
          if (name == kThumbnailFileName || name == "__thumbnail.png.v004-tmp" || name == "__thumbnail.png.v004-prev") continue;
          const auto size = fi->file_size(ec);
          if (ec) break;
          auto handle = rex::filesystem::FileHandle::OpenExisting(fi->path(), rex::filesystem::FileAccess::kGenericWrite);
          if (!handle || !handle->Flush()) return X_ERROR_ACCESS_DENIED;
          nonempty_payload |= size != 0;
        }
        if (ec) return X_ERROR_ACCESS_DENIED;
        if (nonempty_payload) {
          if (!SaveReplaceTransaction::RetirePendingFor(path, ec)) return X_ERROR_ACCESS_DENIED;
        } else {
          REXSYS_WARN("[save] empty replacement; prior version retained and recovery remains pending");
        }
      }
    }
    package = DetachPackage(it);
  }
  // The path and name are recorded before destroying the package, which is what holds them.
  const std::filesystem::path path = package->package_path();
  const std::string name = package->GetPackageContentData().file_name();
  const bool marketplace = IsMarketplace(package->GetPackageContentData().content_type);
  delete package;  // unmounts the guest drive: from here on the files are in place
  global_lock.unlock();

  if (marketplace) {
    // DLC is read-only and hundreds of MB: never copied to content_backup_root.
    REXSYS_INFO("[dlc] unmount '{}' (root {})", name, root_name);
    return X_ERROR_SUCCESS;
  }
  REXSYS_INFO("[save] close '{}' (root {}) in {} -> {}", name, root_name,
              rex::path_to_utf8(path), ThatHasInside(path));
  CopyForTheUser(name, path);
  return X_ERROR_SUCCESS;
}

X_RESULT ContentManager::GetContentThumbnail(uint64_t xuid, const XCONTENT_AGGREGATE_DATA& data,
                                             std::vector<uint8_t>* buffer) {
  if (data.content_type == XContentType::kSavedGame && !IsSafeSaveName(data.file_name()))
    return X_ERROR_INVALID_PARAMETER;
  if (!buffer) return X_ERROR_INVALID_PARAMETER;
  auto global_lock = global_critical_region_.Acquire();
  const auto path = ResolvePackagePath(xuid, data) / kThumbnailFileName;
  // Size is capped before allocation and the result is published only after
  // a complete read. No partial image is returned as successful.
  constexpr uint64_t kMaxThumbnailBytes = 16ull << 20;
  buffer->clear();
  const bool ok = ReadPublishedSaveFile(path, data.content_type == XContentType::kSavedGame, [&](const auto& source) {
    std::error_code ec;
    const auto size = std::filesystem::file_size(source, ec);
    if (ec || size > kMaxThumbnailBytes || !size) return false;
    auto file = rex::filesystem::OpenFile(source, "rb");
    if (!file) return false;
    std::vector<uint8_t> candidate(static_cast<size_t>(size));
    const bool read_ok = fread(candidate.data(), 1, candidate.size(), file) == candidate.size();
    const bool close_ok = fclose(file) == 0;
    if (!read_ok || !close_ok) return false;
    *buffer = std::move(candidate);
    return true;
  });
  return ok ? X_ERROR_SUCCESS : X_ERROR_FILE_NOT_FOUND;
}

X_RESULT ContentManager::SetContentThumbnail(uint64_t xuid, const XCONTENT_AGGREGATE_DATA& data,
                                             std::vector<uint8_t> buffer) {
  if (data.content_type == XContentType::kSavedGame && !IsSafeSaveName(data.file_name()))
    return X_ERROR_INVALID_PARAMETER;
  if (buffer.empty() || buffer.size() > (16u << 20)) return X_ERROR_INVALID_PARAMETER;
  auto global_lock = global_critical_region_.Acquire();
  const auto package_path = ResolvePackagePath(xuid, data);
  std::error_code ec;
  // A thumbnail is not a save container. Never create a ghost save slot.
  if (!std::filesystem::is_directory(package_path, ec) || ec) return X_ERROR_FILE_NOT_FOUND;
  const auto path = package_path / kThumbnailFileName;
  auto temporary = path;
  temporary += ".v004-tmp";
  auto file = rex::filesystem::OpenFile(temporary, "wb");
  if (!file) return X_ERROR_ACCESS_DENIED;
  bool ok = fwrite(buffer.data(), 1, buffer.size(), file) == buffer.size();
  ok = (fflush(file) == 0) && ok;
  ok = (fclose(file) == 0) && ok;
  if (ok) {
    auto handle = rex::filesystem::FileHandle::OpenExisting(temporary, rex::filesystem::FileAccess::kGenericWrite);
    ok = handle && handle->Flush();
  }
  if (ok) ok = PublishSaveFile(temporary, path, ec);
  if (!ok) return X_ERROR_FUNCTION_FAILED;
  return X_ERROR_SUCCESS;
}

X_RESULT ContentManager::DeleteContent(uint64_t xuid, const XCONTENT_AGGREGATE_DATA& data) {
  if (data.content_type == XContentType::kSavedGame && !IsSafeSaveName(data.file_name()))
    return X_ERROR_INVALID_PARAMETER;
  auto global_lock = global_critical_region_.Acquire();

  if (IsContentOpen(data)) {
    // TODO(Gliniak): Get real error code for this case.
    return X_ERROR_ACCESS_DENIED;
  }

  auto package_path = ResolvePackagePath(xuid, data);
  std::error_code ec;
  if (data.content_type == XContentType::kSavedGame &&
      !SaveReplaceTransaction::RetirePendingFor(package_path, ec)) return X_ERROR_ACCESS_DENIED;
  auto dir_removed = std::filesystem::remove_all(package_path, ec);
  if (ec) {
    return X_ERROR_ACCESS_DENIED;
  }

  uint64_t used_xuid = (data.xuid != uint64_t(-1) && data.xuid != 0) ? uint64_t(data.xuid) : xuid;
  auto header_path =
      ResolvePackageHeaderPath(data.file_name(), used_xuid, data.title_id, data.content_type);
  std::error_code ec2;
  bool header_removed = std::filesystem::remove(header_path, ec2);
  if (ec2) return X_ERROR_ACCESS_DENIED;
  if (data.content_type == XContentType::kSavedGame) {
    // Do not delete an old backup. Rename it to a unique archival name so
    // a later create cannot read it as the current generation.
    auto prev = header_path; prev += ".v004-prev";
    if (std::filesystem::exists(prev, ec2)) {
      if (ec2) return X_ERROR_ACCESS_DENIED;
      bool archived = false;
      for (unsigned n = 0; n < 10000; ++n) {
        auto archive = header_path; archive += ".v004-deleted-" + std::to_string(n);
        if (std::filesystem::exists(archive, ec2)) { if (ec2) return X_ERROR_ACCESS_DENIED; continue; }
        if (ec2) return X_ERROR_ACCESS_DENIED;
        std::filesystem::rename(prev, archive, ec2);
        if (ec2) return X_ERROR_ACCESS_DENIED;
        archived = true; break;
      }
      if (!archived) return X_ERROR_ACCESS_DENIED;
    } else if (ec2) return X_ERROR_ACCESS_DENIED;
  }

  if (dir_removed > 0 || header_removed) {
    return X_ERROR_SUCCESS;
  }
  return X_ERROR_FILE_NOT_FOUND;
}

X_RESULT ContentManager::UnmountContent(uint64_t xuid, const XCONTENT_AGGREGATE_DATA& data) {
  ContentPackage* package = nullptr;
  {
    auto global_lock = global_critical_region_.Acquire();
    auto it = FindOpenPackageByData(data);
    if (it == open_packages_.end()) {
      return X_ERROR_FILE_NOT_FOUND;
    }
    package = DetachPackage(it);
  }
  delete package;
  return X_ERROR_SUCCESS;
}

X_RESULT ContentManager::UnmountAndDeleteContent(uint64_t xuid,
                                                 const XCONTENT_AGGREGATE_DATA& data) {
  if (data.content_type == XContentType::kSavedGame && !IsSafeSaveName(data.file_name()))
    return X_ERROR_INVALID_PARAMETER;
  auto delete_lock = global_critical_region_.Acquire();
  // Unmount phase: tolerant of not-mounted state
  ContentPackage* package = nullptr;
  {
    auto global_lock = global_critical_region_.Acquire();
    auto it = FindOpenPackageByData(data);
    if (it != open_packages_.end()) {
      package = DetachPackage(it);
    }
  }
  delete package;

  // Delete phase: remove package directory and .header file
  auto package_path = ResolvePackagePath(xuid, data);

  uint64_t used_xuid = (data.xuid != uint64_t(-1) && data.xuid != 0) ? uint64_t(data.xuid) : xuid;
  auto header_path =
      ResolvePackageHeaderPath(data.file_name(), used_xuid, data.title_id, data.content_type);

  std::error_code ec;
  if (data.content_type == XContentType::kSavedGame &&
      !SaveReplaceTransaction::RetirePendingFor(package_path, ec)) return X_ERROR_ACCESS_DENIED;
  auto dir_removed = std::filesystem::remove_all(package_path, ec);
  if (ec) {
    return X_ERROR_ACCESS_DENIED;
  }

  std::error_code ec2;
  bool header_removed = std::filesystem::remove(header_path, ec2);
  if (ec2) return X_ERROR_ACCESS_DENIED;
  if (data.content_type == XContentType::kSavedGame) {
    // Do not delete an old backup. Rename it to a unique archival name so
    // a later create cannot read it as the current generation.
    auto prev = header_path; prev += ".v004-prev";
    if (std::filesystem::exists(prev, ec2)) {
      if (ec2) return X_ERROR_ACCESS_DENIED;
      bool archived = false;
      for (unsigned n = 0; n < 10000; ++n) {
        auto archive = header_path; archive += ".v004-deleted-" + std::to_string(n);
        if (std::filesystem::exists(archive, ec2)) { if (ec2) return X_ERROR_ACCESS_DENIED; continue; }
        if (ec2) return X_ERROR_ACCESS_DENIED;
        std::filesystem::rename(prev, archive, ec2);
        if (ec2) return X_ERROR_ACCESS_DENIED;
        archived = true; break;
      }
      if (!archived) return X_ERROR_ACCESS_DENIED;
    } else if (ec2) return X_ERROR_ACCESS_DENIED;
  }

  if (dir_removed > 0 || header_removed) {
    return X_ERROR_SUCCESS;
  }
  return X_ERROR_FILE_NOT_FOUND;
}

std::filesystem::path ContentManager::ResolveGameUserContentPath() {
  auto title_id = fmt::format("{:08X}", kernel_state_->title_id());
  auto user_name = rex::to_path(kernel_state_->user_profile()->name());

  // Per-game per-profile data location:
  // content_root/title_id/profile/user_name
  return root_path_ / title_id / kGameUserContentDirName / user_name;
}

std::unordered_map<string::string_key_case, ContentPackage*,
                   string::string_key_case::Hash>::iterator
ContentManager::FindOpenPackageByData(const XCONTENT_AGGREGATE_DATA& data) {
  // Resolve kCurrentlyRunningTitleId so both sides compare actual title IDs.
  uint32_t query_title = data.title_id;
  if (query_title == kCurrentlyRunningTitleId) {
    query_title = kernel_state_->title_id();
  }

  for (auto it = open_packages_.begin(); it != open_packages_.end(); ++it) {
    const auto& pkg = it->second->GetPackageContentData();

    uint32_t pkg_title = pkg.title_id;
    if (pkg_title == kCurrentlyRunningTitleId) {
      pkg_title = kernel_state_->title_id();
    }

    // Match on content_type + file_name + resolved title_id.
    // device_id is a virtual storage selector, not a content identifier.
    if (data.content_type == pkg.content_type && data.file_name() == pkg.file_name() &&
        query_title == pkg_title) {
      return it;
    }
  }
  return open_packages_.end();
}

ContentPackage* ContentManager::DetachPackage(
    std::unordered_map<string::string_key_case, ContentPackage*,
                       string::string_key_case::Hash>::iterator it) {
  CloseOpenedFilesFromContent(it->first.view());
  ContentPackage* package = it->second;
  open_packages_.erase(it);
  return package;
}

bool ContentManager::IsContentOpen(const XCONTENT_AGGREGATE_DATA& data) const {
  return std::any_of(open_packages_.cbegin(), open_packages_.cend(), [&data](const auto& content) {
    return data == content.second->GetPackageContentData();
  });
}

std::filesystem::path ContentManager::GetOpenPackagePath(const std::string_view root_name) const {
  auto it = open_packages_.find(string::string_key_case(root_name));
  if (it == open_packages_.end()) {
    return {};
  }
  return it->second->package_path();
}

X_RESULT ContentManager::FlushContent(std::string_view root_name) {
  auto global_lock = global_critical_region_.Acquire();
  const auto it = open_packages_.find(string::string_key_case(root_name));
  if (it == open_packages_.end() || !it->second->mounted()) return X_ERROR_FILE_NOT_FOUND;
  const auto& prefix = it->second->device_path();
  if (prefix.empty()) return X_ERROR_ACCESS_DENIED;
  using A = rex::filesystem::FileAccess;
  constexpr uint32_t writable = A::kGenericWrite | A::kGenericAll | A::kFileWriteData | A::kFileAppendData;
  const auto files = kernel_state_->object_table()->GetObjectsByType<XFile>(XObject::Type::File);
  uint32_t flushed = 0, failures = 0;
  for (const auto& file : files) {
    if (!file->entry() || !(file->file_access() & writable) ||
        !rex::string::utf8_starts_with(file->entry()->absolute_path(), prefix)) continue;
    ++flushed;
    if (file->Flush() != X_STATUS_SUCCESS) ++failures;
  }
  REXSYS_INFO("[save] flush root '{}' writable_handles={} failures={}", root_name, flushed, failures);
  return failures ? X_ERROR_ACCESS_DENIED : X_ERROR_SUCCESS;
}

void ContentManager::CloseOpenedFilesFromContent(const std::string_view root_name) {
  // TODO(Gliniak): Cleanup this code to care only about handles
  // related to provided content
  const std::vector<object_ref<XFile>> all_files_handles =
      kernel_state_->object_table()->GetObjectsByType<XFile>(XObject::Type::File);

  std::string resolved_path = "";
  if (!kernel_state_->file_system()->FindSymbolicLink(std::string(root_name) + ':', resolved_path) ||
      resolved_path.empty()) {
    REXSYS_WARN("[save] no resolved mount for close: {}", root_name);
    return;
  }

  for (const object_ref<XFile>& file : all_files_handles) {
    if (!file->entry()) continue;
    std::string file_path = file->entry()->absolute_path();
    bool is_file_inside_content = rex::string::utf8_starts_with(file_path, resolved_path);

    if (is_file_inside_content) {
      file->ReleaseHandle();
    }
  }
}

static X_RESULT ExtractEntry(rex::filesystem::Entry* entry,
                             const std::filesystem::path& base_path) {
  auto dest_path = base_path / rex::to_path(rex::string::utf8_fix_path_separators(entry->path()));

  if (entry->attributes() & rex::filesystem::kFileAttributeDirectory) {
    std::error_code ec;
    std::filesystem::create_directories(dest_path, ec);
    if (ec) {
      return X_ERROR_ACCESS_DENIED;
    }
    return X_ERROR_SUCCESS;
  }

  // Ensure parent directory exists
  std::error_code ec;
  std::filesystem::create_directories(dest_path.parent_path(), ec);

  rex::filesystem::File* in_file = nullptr;
  X_STATUS status = entry->Open(rex::filesystem::FileAccess::kFileReadData, &in_file);
  if (status != X_STATUS_SUCCESS) {
    return X_ERROR_ACCESS_DENIED;
  }

  auto out_file = rex::filesystem::OpenFile(dest_path, "wb");
  if (!out_file) {
    in_file->Destroy();
    return X_ERROR_ACCESS_DENIED;
  }

  constexpr size_t kBufferSize = 4 * 1024 * 1024;  // 4 MiB
  auto buffer = std::make_unique<uint8_t[]>(kBufferSize);
  size_t remaining = entry->size();
  size_t offset = 0;

  while (remaining > 0) {
    size_t bytes_read = 0;
    size_t to_read = std::min(remaining, kBufferSize);
    in_file->ReadSync(std::span<uint8_t>(buffer.get(), to_read), offset, &bytes_read);
    if (bytes_read == 0) {
      break;
    }
    fwrite(buffer.get(), 1, bytes_read, out_file);
    offset += bytes_read;
    remaining -= bytes_read;
  }

  fclose(out_file);
  in_file->Destroy();
  return X_ERROR_SUCCESS;
}

X_RESULT ContentManager::InstallContent(const std::filesystem::path& package_path) {
  if (!std::filesystem::exists(package_path)) {
    return X_ERROR_FILE_NOT_FOUND;
  }

  // Mount the STFS package as a virtual filesystem device
  auto device = std::make_unique<rex::filesystem::StfsContainerDevice>("", package_path);
  if (!device->Initialize()) {
    return X_ERROR_ACCESS_DENIED;
  }

  // Derive install destination:
  // root_path_/0000000000000000/{title_id}/00000002/{filename}/
  auto file_name = rex::path_to_utf8(package_path.filename());

  XCONTENT_AGGREGATE_DATA content_data{};
  content_data.device_id = static_cast<uint32_t>(DummyDeviceId::HDD);
  content_data.content_type = XContentType::kMarketplaceContent;
  content_data.title_id = kernel_state_->title_id();
  content_data.xuid = 0;
  content_data.set_file_name(file_name);

  // Read display name from STFS metadata
  auto display_name = device->header().metadata.display_name(rex::system::XLanguage::kEnglish);
  if (!display_name.empty()) {
    content_data.set_display_name(display_name);
  } else {
    content_data.set_display_name(rex::path_to_utf16(package_path.filename()));
  }

  auto install_path = ResolvePackagePath(0, content_data);

  // Create destination directory
  std::error_code ec;
  std::filesystem::create_directories(install_path, ec);
  if (ec) {
    return X_ERROR_ACCESS_DENIED;
  }

  // Extract all files breadth-first
  auto* root = device->ResolvePath("");
  if (!root) {
    return X_ERROR_ACCESS_DENIED;
  }

  std::queue<rex::filesystem::Entry*> queue;
  queue.push(root);

  while (!queue.empty()) {
    auto* entry = queue.front();
    queue.pop();

    for (auto& child : entry->children()) {
      queue.push(child.get());
    }

    auto result = ExtractEntry(entry, install_path);
    if (result != X_ERROR_SUCCESS) {
      return result;
    }
  }

  // Compute license mask from STFS header licenses
  uint32_t license_mask = 0;
  for (size_t i = 0; i < 0x10; i++) {
    if (device->header().header.licenses[i].license_flags) {
      license_mask |= device->header().header.licenses[i].license_bits;
    }
  }

  // Write .header file
  return WriteContentHeaderFile(0, content_data, license_mask);
}

}  // namespace xam
}  // namespace system
}  // namespace rex
