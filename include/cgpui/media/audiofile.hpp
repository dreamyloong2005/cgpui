#pragma once

#include "cgpui/media/decoder.hpp"

#include <filesystem>

namespace cgpui::media {

// macOS AudioToolbox. Trusted, stable local WAV/AIFF/CAF regular files only.
// Seekable signed PCM16, mono or stereo at an integer 8-192 kHz. No resampling,
// device, or video output. File size <= 8 GiB; duration <= seven days.
[[nodiscard]] Result<std::unique_ptr<Decoder>> open_audiofile(
    const std::filesystem::path& path, std::stop_token stop = {});

} // namespace cgpui::media
