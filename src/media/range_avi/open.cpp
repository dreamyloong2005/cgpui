#include "cgpui/media/range_avi.hpp"

#include "../range_avi_internal.hpp"
#include "source_internal.hpp"

#include <utility>

namespace cgpui::media {

Result<std::unique_ptr<Decoder>> range_avi::open(RangeGrant grant, std::stop_token stop, avi::DecodeJpeg jpeg) try {
  if (auto ok = byte_range::validate(grant, stop); !ok) return std::unexpected(ok.error());
  auto source = std::make_unique<range_avi::Source>(std::move(grant));
  if (auto ok = source->prepare(stop); !ok) return std::unexpected(ok.error());
  return avi::open_indexed(std::move(source), stop, jpeg);
} catch (const std::bad_alloc&) {
  return std::unexpected(Error::limit);
}

Result<std::unique_ptr<Decoder>> open_range_avi(RangeGrant grant, std::stop_token stop) {
  return range_avi::open(std::move(grant), stop, nullptr);
}

} // namespace cgpui::media
