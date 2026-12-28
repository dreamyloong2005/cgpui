#pragma once

#include "cgpui/media/decoder.hpp"

#include <filesystem>

namespace cgpui::media {

// cgpui.media-avi: a trusted, seekable local AVI 1.0 file, not a URL.
// One BI_RGB video stream (24/32-bit DIB), optionally mono/stereo PCM16.
// Scans chunk headers on the decoder worker; reads media payloads on demand.
[[nodiscard]] Result<std::unique_ptr<Decoder>> open_avi(
    const std::filesystem::path& path, std::stop_token stop = {});

} // namespace cgpui::media
