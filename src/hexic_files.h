#pragma once
// Rewriting a game text file in place (hexic_title.h, hexic_language.h).

#include <windows.h>

#include <filesystem>
#include <fstream>
#include <string>

#include <rex/logging.h>

namespace hexic_files {

// Writes the whole file beside the old one and then swaps it in, so a start cut
// off half-way (power, a full disk) never leaves the game a broken file.
inline bool Replace(const std::filesystem::path& path, const std::string& text) {
  std::filesystem::path temporary = path;
  temporary += L".new";
  std::ofstream out(temporary, std::ios::binary | std::ios::trunc);
  out.write(text.data(), static_cast<std::streamsize>(text.size()));
  out.close();
  if (out && MoveFileExW(temporary.c_str(), path.c_str(), MOVEFILE_REPLACE_EXISTING)) return true;
  std::error_code ec;
  std::filesystem::remove(temporary, ec);
  REXLOG_WARN("[files] could not rewrite {}", path.filename().string());
  return false;
}

}  // namespace hexic_files
