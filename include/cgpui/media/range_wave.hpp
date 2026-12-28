#pragma once

#include "cgpui/media/byte_range.hpp"

namespace cgpui::media {

// Finite, seekable PCM16 RIFF/WAVE. No URL handling, file fallback, retry
// or persistent cache. Open and drive on a decoder worker, never in render.
[[nodiscard]] Result<std::unique_ptr<Decoder>> open_range_wave(RangeGrant grant, std::stop_token stop = {});

} // namespace cgpui::media
