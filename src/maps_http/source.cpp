#include "http_internal.hpp"
#include "cgpui/maps/http.hpp"
#include "cgpui/core/utf8.hpp"

#include <stdexcept>
#include <utility>

namespace cgpui::maps {

struct HttpSource::Config {
  http::Endpoint endpoint;
  std::string credit;
  TilePolicy limits;
};

HttpSource::HttpSource(HttpGrant grant) {
  auto endpoint = http::parse_endpoint(grant.prefix);
  const auto permission = endpoint.secure ? TileAccess::https : TileAccess::loopback_test;
  if (grant.access != permission || !grant.cache_seconds || grant.cache_seconds > 86400 ||
      grant.attribution.size() > 1024 || !utf8::single_line(grant.attribution) ||
      grant.attribution.find_first_not_of(' ') == std::string::npos)
    throw std::invalid_argument("Invalid HTTP tile grant");
  config_ = std::make_shared<const Config>(Config{
      std::move(endpoint), std::move(grant.attribution), {grant.cache_seconds, grant.prefetch}});
}

std::string HttpSource::attribution() const { return config_->credit; }
TilePolicy HttpSource::policy() const { return config_->limits; }

std::expected<DecodedImageBitmap, std::string>
HttpSource::load(TileId id, std::stop_token stop) const {
  if (stop.stop_requested()) return std::unexpected("cancelled");
  if (!id.valid()) return std::unexpected("invalid XYZ address");
  const auto& target = config_->endpoint;
  const auto path = target.prefix + detail::tile_name(id);
  const auto reply = http::get(target, path, stop);
  if (stop.stop_requested()) return std::unexpected("cancelled");
  if (!reply) return std::unexpected(reply.error());
  if (!http::cacheable(reply->headers, reply->bytes.size(), config_->limits.lifetime_seconds))
    return std::unexpected("HTTP tile response not eligible for cache");
  return detail::decode_tile_png(reply->bytes, stop);
}

} // namespace cgpui::maps
