#include "cgpui/media/http_avi.hpp"

#include "../http_grant_internal.hpp"
#include "cgpui/media/range_avi.hpp"

#include <utility>

namespace cgpui::media {

Result<std::unique_ptr<Decoder>> open_http_avi(HttpRangeGrant grant, std::stop_token stop) {
  auto source = http_range::authorize(std::move(grant), http_range::Content::avi, stop);
  if (!source) return std::unexpected(source.error());
  return open_range_avi(std::move(*source), stop);
}

} // namespace cgpui::media
