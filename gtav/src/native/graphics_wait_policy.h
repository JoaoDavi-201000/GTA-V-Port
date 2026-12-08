#pragma once
#include <cstdint>
namespace gtav::native::perf {
enum class ResourceUse : uint8_t { Unknown, ColorWrite, DepthWrite, ShaderRead, DepthRead, Transfer, General, Other };
constexpr bool CanUseGraphicsReadWait(bool native_switch, bool enabled, ResourceUse before, ResourceUse after) {
 return native_switch && enabled &&
  (before==ResourceUse::ColorWrite || before==ResourceUse::DepthWrite) &&
  (after==ResourceUse::ShaderRead || after==ResourceUse::DepthRead);
}
constexpr bool TransferToAttachment(bool native_switch, ResourceUse before, ResourceUse after) {
 return native_switch && before==ResourceUse::Transfer &&
  (after==ResourceUse::ColorWrite || after==ResourceUse::DepthWrite);
}
}
