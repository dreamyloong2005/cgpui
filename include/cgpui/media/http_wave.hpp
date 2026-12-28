#pragma once

#include "cgpui/media/http_range.hpp"

namespace cgpui::media {

using WaveAccess = HttpRangeAccess;
using HttpWaveGrant = HttpRangeGrant;

// Use on a decoder worker. Stop is observed between blocking operations.
[[nodiscard]] Result<std::unique_ptr<Decoder>> open_http_wave(HttpWaveGrant grant, std::stop_token stop = {});

} // namespace cgpui::media
