#pragma once

#include "../http_grant_internal.hpp"

namespace cgpui::media::http_range {

inline constexpr unsigned max_headers = 16384, timeout_ms = 5000;
struct Endpoint {
  std::string host, path;
  unsigned port;
  bool secure;
  Content content;
};

Result<Endpoint> endpoint(std::string_view url, HttpRangeAccess access, Content content);
Result<RangeReply> parse(std::string_view headers, std::size_t written, Content content);
Result<RangeReply> get(const Endpoint& server, std::uint64_t first, std::span<std::uint8_t> destination,
                       std::string_view etag, std::stop_token stop);

// Call only after RangeGrant validation. Includes the final CRLF on each
// line, but not an empty line; used by the WinHTTP adapter.
std::string request_headers(std::uint64_t first, std::size_t count, std::string_view etag);

} // namespace cgpui::media::http_range
