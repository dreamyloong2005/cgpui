#pragma once

#include "cgpui/media/byte_range.hpp"
#include "cgpui/media/http_range.hpp"

namespace cgpui::media::http_range {

// Selected by the receiving decoder, not by the file extension or server.
enum class Content { wave, avi };

Result<RangeGrant> authorize(HttpRangeGrant grant, Content content, std::stop_token stop);

} // namespace cgpui::media::http_range
