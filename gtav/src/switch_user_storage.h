#pragma once
#include <filesystem>
#include <string>
#include <string_view>
namespace gtav::startup {
bool SelectSessionUser();
const std::filesystem::path& SessionUserRoot();
enum class LegacyChoice { Claim, Separate, Cancel };
LegacyChoice ConfirmLegacySave(std::string_view nickname);
void LogSessionUser();
}
