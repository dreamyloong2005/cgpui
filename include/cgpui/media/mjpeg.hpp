#pragma once

#include "cgpui/media/decoder.hpp"

#include <filesystem>

namespace cgpui::media {

// cgpui.media-mjpeg: trusted local AVI 1.0, DIB or 24-bit MJPG, optional PCM16.
// Each non-empty MJPG packet must contain one self-contained baseline JPEG.
[[nodiscard]] Result<std::unique_ptr<Decoder>> open_avi_mjpeg(
    const std::filesystem::path& path, std::stop_token stop = {});

} // namespace cgpui::media
