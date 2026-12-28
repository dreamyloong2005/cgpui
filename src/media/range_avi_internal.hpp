#pragma once

#include "avi_mjpeg_internal.hpp"
#include "cgpui/media/byte_range.hpp"

namespace cgpui::media::range_avi {

// A non-null decoder selects MJPG exclusively for indexed sources.
Result<std::unique_ptr<Decoder>> open(RangeGrant grant, std::stop_token stop, avi::DecodeJpeg jpeg);

} // namespace cgpui::media::range_avi
