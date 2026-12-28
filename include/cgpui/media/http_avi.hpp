#pragma once

#include "cgpui/media/http_range.hpp"

namespace cgpui::media {

// Use on a decoder worker. Stop is observed between blocking operations.
[[nodiscard]] Result<std::unique_ptr<Decoder>> open_http_avi(HttpRangeGrant grant, std::stop_token stop = {});

} // namespace cgpui::media
