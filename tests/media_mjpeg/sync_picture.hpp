#pragma once

#include "cgpui/media/decoder.hpp"

#include <array>
#include <cstdlib>
#include <filesystem>
#include <fstream>
#include <string_view>

namespace mjpeg_sync {

// open_avi_mjpeg also accepts DIBs. Require the layout of the generated
// reference file so a renamed DIB cannot satisfy an MJPG probe.
inline bool fixture(const std::filesystem::path& file) {
  std::error_code ec;
  if (!std::filesystem::is_regular_file(file, ec) || std::filesystem::file_size(file, ec) != 1'214'058)
    return false;
  std::array<char, 334> prefix;
  std::ifstream stream(file, std::ios::binary);
  if (!stream.read(prefix.data(), prefix.size())) return false;
  const std::string_view data(prefix.data(), prefix.size());
  return data.starts_with("RIFF") && data.substr(8, 4) == "AVI " && data.substr(108, 8) == "vidsMJPG" &&
         data.substr(164, 4) == "strf" && data.substr(188, 4) == "MJPG" &&
         data.substr(320, 8) == "movi00dc" && data.ends_with("\xff\xd8");
}

inline bool picture(const cgpui::media::VideoFrame& frame, int n) {
  if (n < 0 || n >= 150 || frame.rgba.size() != 128 * 80 * 4) return false;
  const auto gray = [&](int x, int y, int value) {
    const auto* p = frame.rgba.data() + (128 * y + x) * 4;
    return p[0] == value && p[1] == value && p[2] == value && p[3] == 255;
  };
  if (!gray(4, 4, 48) || !gray(4, 76, 16) || !gray(108, 36, n % 25 ? 64 : 240)) return false;
  const auto* accent = frame.rgba.data() + (128 * 4 + 20 + 16 * (n / 25)) * 4;
  if (std::abs(accent[0] - 252) > 1 || std::abs(accent[1] - 224) > 1 ||
      std::abs(accent[2] - 81) > 1 || accent[3] != 255) return false;
  for (int i = 0; i < 8; ++i)
    if (!gray(12 + i * 8, 36, n & (1 << i) ? 224 : 40)) return false;
  return true;
}

} // namespace mjpeg_sync
