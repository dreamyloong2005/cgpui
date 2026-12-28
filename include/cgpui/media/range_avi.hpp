#pragma once

#include "cgpui/media/byte_range.hpp"

namespace cgpui::media {

// Finite AVI 1.0 with a trailing, movi-relative idx1. One BI_RGB video
// stream, optional PCM16 second stream. The grant is never a path or URL.
// Open reads metadata only; playback checks each referenced chunk header.
[[nodiscard]] Result<std::unique_ptr<Decoder>> open_range_avi(RangeGrant grant, std::stop_token stop = {});

} // namespace cgpui::media
