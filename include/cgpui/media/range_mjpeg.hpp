#pragma once

#include "cgpui/media/byte_range.hpp"

namespace cgpui::media {

// Finite AVI 1.0, movi-relative idx1, independent baseline MJPG frames
// and optional PCM16. Does not fall back to DIB or fetch an entire file.
[[nodiscard]] Result<std::unique_ptr<Decoder>> open_range_mjpeg(RangeGrant grant, std::stop_token stop = {});

} // namespace cgpui::media
