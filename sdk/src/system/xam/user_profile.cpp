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

#include <sstream>

#include <fmt/format.h>

#include <rex/logging.h>
#include <rex/system/kernel_state.h>
#include <rex/system/xam/user_profile.h>
#include <rex/system/xam/save_file_publish.h>
#include <rex/filesystem.h>

namespace rex {
namespace system {
namespace xam {

UserProfile::UserProfile() {
  // 58410A1F checks the user XUID against a mask of 0x00C0000000000000 (3<<54),
  // if non-zero, it prevents the user from playing the game.
  // "You do not have permissions to perform this operation."
  xuid_ = 0xB13EBABEBABEBABE;
  name_ = "User";

  // https://cs.rin.ru/forum/viewtopic.php?f=38&t=60668&hilit=gfwl+live&start=195
  // https://github.com/arkem/py360/blob/master/py360/constants.py
  // XPROFILE_GAMER_YAXIS_INVERSION
  AddSetting(std::make_unique<Int32Setting>(0x10040002, 0));
  // XPROFILE_OPTION_CONTROLLER_VIBRATION
  AddSetting(std::make_unique<Int32Setting>(0x10040003, 3));
  // XPROFILE_GAMERCARD_ZONE
  AddSetting(std::make_unique<Int32Setting>(0x10040004, 0));
  // XPROFILE_GAMERCARD_REGION
  AddSetting(std::make_unique<Int32Setting>(0x10040005, 0));
  // XPROFILE_GAMERCARD_CRED
  AddSetting(std::make_unique<Int32Setting>(0x10040006, 0xFA));
  // XPROFILE_GAMERCARD_REP
  AddSetting(std::make_unique<FloatSetting>(0x5004000B, 0.0f));
  // XPROFILE_OPTION_VOICE_MUTED
  AddSetting(std::make_unique<Int32Setting>(0x1004000C, 0));
  // XPROFILE_OPTION_VOICE_THRU_SPEAKERS
  AddSetting(std::make_unique<Int32Setting>(0x1004000D, 0));
  // XPROFILE_OPTION_VOICE_VOLUME
  AddSetting(std::make_unique<Int32Setting>(0x1004000E, 0x64));
  // XPROFILE_GAMERCARD_MOTTO
  AddSetting(std::make_unique<UnicodeSetting>(0x402C0011, u""));
  // XPROFILE_GAMERCARD_TITLES_PLAYED
  AddSetting(std::make_unique<Int32Setting>(0x10040012, 1));
  // XPROFILE_GAMERCARD_ACHIEVEMENTS_EARNED
  AddSetting(std::make_unique<Int32Setting>(0x10040013, 0));
  // XPROFILE_GAMER_DIFFICULTY
  AddSetting(std::make_unique<Int32Setting>(0x10040015, 0));
  // XPROFILE_GAMER_CONTROL_SENSITIVITY
  AddSetting(std::make_unique<Int32Setting>(0x10040018, 0));
  // Preferred color 1
  AddSetting(std::make_unique<Int32Setting>(0x1004001D, 0xFFFF0000u));
  // Preferred color 2
  AddSetting(std::make_unique<Int32Setting>(0x1004001E, 0xFF00FF00u));
  // XPROFILE_GAMER_ACTION_AUTO_AIM
  AddSetting(std::make_unique<Int32Setting>(0x10040022, 1));
  // XPROFILE_GAMER_ACTION_AUTO_CENTER
  AddSetting(std::make_unique<Int32Setting>(0x10040023, 0));
  // XPROFILE_GAMER_ACTION_MOVEMENT_CONTROL
  AddSetting(std::make_unique<Int32Setting>(0x10040024, 0));
  // XPROFILE_GAMER_RACE_TRANSMISSION
  AddSetting(std::make_unique<Int32Setting>(0x10040026, 0));
  // XPROFILE_GAMER_RACE_CAMERA_LOCATION
  AddSetting(std::make_unique<Int32Setting>(0x10040027, 0));
  // XPROFILE_GAMER_RACE_BRAKE_CONTROL
  AddSetting(std::make_unique<Int32Setting>(0x10040028, 0));
  // XPROFILE_GAMER_RACE_ACCELERATOR_CONTROL
  AddSetting(std::make_unique<Int32Setting>(0x10040029, 0));
  // XPROFILE_GAMERCARD_TITLE_CRED_EARNED
  AddSetting(std::make_unique<Int32Setting>(0x10040038, 0));
  // XPROFILE_GAMERCARD_TITLE_ACHIEVEMENTS_EARNED
  AddSetting(std::make_unique<Int32Setting>(0x10040039, 0));

  // If we set this, games will try to get it.
  // XPROFILE_GAMERCARD_PICTURE_KEY
  AddSetting(std::make_unique<UnicodeSetting>(0x4064000F, u"gamercard_picture_key"));

  // XPROFILE_TITLE_SPECIFIC1
  AddSetting(std::make_unique<BinarySetting>(0x63E83FFF));
  // XPROFILE_TITLE_SPECIFIC2
  AddSetting(std::make_unique<BinarySetting>(0x63E83FFE));
  // XPROFILE_TITLE_SPECIFIC3
  AddSetting(std::make_unique<BinarySetting>(0x63E83FFD));
}

bool UserProfile::AddSetting(std::unique_ptr<Setting> setting) {
  if (setting->is_set && setting->is_title_specific()) {
    if (!kernel_state_ || !SaveSetting(setting.get())) return false;
    setting->loaded_title_id = kernel_state_->title_id();
  }
  Setting* previous_setting = setting.get();
  std::swap(settings_[setting->setting_id], previous_setting);

  if (previous_setting) {
    // replace: swap out the old setting from the owning list
    for (auto vec_it = setting_list_.begin(); vec_it != setting_list_.end(); ++vec_it) {
      if (vec_it->get() == previous_setting) {
        vec_it->swap(setting);
        break;
      }
    }
  } else {
    // new setting: add to the owning list
    setting_list_.push_back(std::move(setting));
  }
  return true;
}

UserProfile::Setting* UserProfile::GetSetting(uint32_t setting_id) {
  auto it = settings_.find(setting_id);
  if (it == settings_.end()) {
    Setting::Key key{};
    key.value = setting_id;
    if ((setting_id & 0x3F00) != 0x3F00 ||
        key.type != uint32_t(Setting::Type::BINARY) || !key.size)
      return nullptr;
    if (!AddSetting(std::make_unique<BinarySetting>(setting_id))) return nullptr;
    it = settings_.find(setting_id);
  }
  UserProfile::Setting* setting = it->second;
  if (setting->is_title_specific()) {
    // If what we have loaded in memory isn't for the title that is running
    // right now, then load it from disk.
    if (kernel_state_->title_id() != setting->loaded_title_id) {
      LoadSetting(setting);
    }
  }
  return setting;
}

void UserProfile::LoadSetting(UserProfile::Setting* setting) {
  if (setting->is_title_specific()) {
    auto content_dir = kernel_state_->content_manager()->ResolveGameUserContentPath();
    auto setting_id = fmt::format("{:08X}", setting->setting_id);
    auto file_path = content_dir / setting_id;
    Setting::Key key{};
    key.value = setting->setting_id;
    // A setting loaded for another title must not leak into the current title.
    setting->is_set = false;
    const bool loaded = ReadPublishedSaveFile(file_path, true, [&](const auto& path) {
      auto file = rex::filesystem::OpenFile(path, "rb");
      if (!file) return false;
      const bool seek_ok = fseek(file, 0, SEEK_END) == 0;
      const long size = seek_ok ? ftell(file) : -1;
      if (size < 0 || uint64_t(size) > key.size || fseek(file, 0, SEEK_SET) != 0) {
        fclose(file);
        return false;
      }
      std::vector<uint8_t> serialized_data(static_cast<size_t>(size));
      const bool read_ok = fread(serialized_data.data(), 1, serialized_data.size(), file) == serialized_data.size();
      const bool close_ok = fclose(file) == 0;
      if (!read_ok || !close_ok) return false;
      setting->Deserialize(std::move(serialized_data));
      if (path != file_path)
        REXSYS_WARN("[save] recovered profile setting {:08X} from previous generation", setting->setting_id);
      return true;
    });
    if (!loaded) setting->is_set = false;
    setting->loaded_title_id = kernel_state_->title_id();
  } else {
    // Unsupported for now.  Other settings aren't per-game and need to be
    // stored some other way.
    REXSYS_WARN("Attempting to load unsupported profile setting from disk");
  }
}

bool UserProfile::SaveSetting(UserProfile::Setting* setting) {
  if (!setting->is_title_specific()) return false;
  auto serialized_setting = setting->Serialize();
  Setting::Key key{};
  key.value = setting->setting_id;
  if (serialized_setting.size() > key.size) return false;
  auto content_dir = kernel_state_->content_manager()->ResolveGameUserContentPath();
  std::error_code ec;
  std::filesystem::create_directories(content_dir, ec);
  if (ec) return false;
  auto file_path = content_dir / fmt::format("{:08X}", setting->setting_id);
  auto temporary = file_path;
  temporary += ".v004-tmp";
  auto file = rex::filesystem::OpenFile(temporary, "wb");
  if (!file) return false;
  bool ok = fwrite(serialized_setting.data(), 1, serialized_setting.size(), file) == serialized_setting.size();
  ok = (fflush(file) == 0) && ok;
  ok = (fclose(file) == 0) && ok;
  if (ok) {
    auto handle = rex::filesystem::FileHandle::OpenExisting(
        temporary, rex::filesystem::FileAccess::kGenericWrite);
    ok = handle && handle->Flush();
  }
  if (ok) ok = PublishSaveFile(temporary, file_path, ec);
  if (!ok) {
    REXSYS_WARN("[save] profile setting publish failed {:08X}: {}", setting->setting_id, ec.message());
    return false;
  }
  REXSYS_INFO("[save] profile setting persisted {:08X} bytes={}", setting->setting_id,
              serialized_setting.size());
  return true;
}

}  // namespace xam
}  // namespace system
}  // namespace rex
