#include "http_internal.hpp"

#include <utility>

namespace cgpui::media::http_range {

Result<RangeGrant> authorize(HttpRangeGrant grant, Content content, std::stop_token stop) try {
  if (stop.stop_requested() || grant.revoked.stop_requested()) return std::unexpected(Error::cancelled);
  auto server = endpoint(grant.url, grant.access, content);
  if (!server) return std::unexpected(server.error());
  ReadRange read = [selected = std::move(*server)](std::uint64_t first, std::span<std::uint8_t> data,
                                                   std::string_view etag, std::stop_token token) {
    return get(selected, first, data, etag, token);
  };
  return RangeGrant{true, grant.bytes, std::move(grant.etag), std::move(read), grant.revoked};
} catch (const std::bad_alloc&) {
  return std::unexpected(Error::limit);
}

} // namespace cgpui::media::http_range
