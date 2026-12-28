#include "cgpui/media/range_mjpeg.hpp"

#include "../mjpeg_internal.hpp"
#include "../range_avi_internal.hpp"

#include <utility>

namespace cgpui::media {

Result<std::unique_ptr<Decoder>> open_range_mjpeg(RangeGrant grant, std::stop_token stop) {
  return range_avi::open(std::move(grant), stop, mjpeg::decode_picture);
}

} // namespace cgpui::media
