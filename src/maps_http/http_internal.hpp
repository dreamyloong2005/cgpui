#pragma once

#include "../maps/tile_png_internal.hpp"

#include <string_view>
#include <vector>

namespace cgpui::maps::http {

struct Endpoint {
  std::string host, prefix;
  unsigned port;
  bool secure;
};

struct Response {
  // Raw final HTTP headers, including status line and final empty line.
  std::string headers;
  std::vector<std::uint8_t> bytes;
};

inline constexpr std::size_t max_headers = 16 * 1024;
inline constexpr int timeout_ms = 5000;

// Both inputs validated; path is origin-form including endpoint.prefix.
[[nodiscard]] std::expected<Response, std::string>
get(const Endpoint& endpoint, std::string_view path, std::stop_token stop);

[[nodiscard]] Endpoint parse_endpoint(std::string_view base);
[[nodiscard]] bool cacheable(std::string_view headers, std::size_t bytes, unsigned seconds);

} // namespace cgpui::maps::http
