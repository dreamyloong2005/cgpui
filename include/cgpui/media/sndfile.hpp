#pragma once

#include "cgpui/media/decoder.hpp"

#include <filesystem>

namespace cgpui::media {

// Linux, trusted local regular files only. The build needs sndfile.h and the
// worker loads libsndfile.so.1 at runtime; either missing means unavailable.
// Seekable audio, mono or stereo, 8-192 kHz. No device or video output.
[[nodiscard]] Result<std::unique_ptr<Decoder>> open_sndfile(
    const std::filesystem::path& path, std::stop_token stop = {});

} // namespace cgpui::media
