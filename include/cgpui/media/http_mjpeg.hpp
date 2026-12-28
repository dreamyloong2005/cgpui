#pragma once

#include "cgpui/media/http_range.hpp"

namespace cgpui::media {

// Worker-only. Requires an approved static AVI object, not a multipart feed.
[[nodiscard]] Result<std::unique_ptr<Decoder>> open_http_mjpeg(HttpRangeGrant grant, std::stop_token stop = {});

} // namespace cgpui::media
