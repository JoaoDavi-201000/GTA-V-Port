#pragma once
#include <filesystem>
#include <system_error>

namespace rex::system::xam {
// Read a complete primary file first; only use the previous generation when
// the reader rejects the primary. The reader must publish its result only
// after validating the complete payload. Never rename or delete on read.
template <class Read>
inline bool ReadPublishedSaveFile(const std::filesystem::path& destination,
                                  bool allow_previous, Read&& read) {
  if (read(destination)) return true;
  if (!allow_previous) return false;
  auto previous = destination;
  previous += ".v004-prev";
  return read(previous);
}

// Horizon's rename does not promise replacement semantics. Never remove a
// current file before the candidate has been written and flushed.
inline bool PublishSaveFile(const std::filesystem::path& candidate,
                            const std::filesystem::path& destination,
                            std::error_code& ec) {
  namespace fs = std::filesystem;
  ec.clear();
  if (!fs::is_regular_file(candidate, ec) || ec) return false;
  auto previous = destination;
  previous += ".v004-prev";
  const bool has_dest = fs::exists(destination, ec);
  if (ec) return false;
  if (has_dest) {
    if (!fs::is_regular_file(destination, ec) || ec) return false;
    // A prior backup is retired only while the current file still exists.
    if (fs::exists(previous, ec)) {
      if (ec || !fs::is_regular_file(previous, ec) || ec || !fs::remove(previous, ec) || ec)
        return false;
    } else if (ec) return false;
    fs::rename(destination, previous, ec);
    if (ec) return false;
  }
  fs::rename(candidate, destination, ec);
  if (!ec) return true;
  if (has_dest) {
    std::error_code restore_ec;
    if (!fs::exists(destination, restore_ec) && !restore_ec)
      fs::rename(previous, destination, restore_ec);
  }
  return false;
}
}  // namespace rex::system::xam
