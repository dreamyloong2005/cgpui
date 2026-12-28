#pragma once

#include <charconv>
#include <string_view>
#include <system_error>

namespace media_test {

// The test driver may grant a single IPv4 loopback origin, not a URL
// prefix, path or hostname. Check this independently of the HTTP backend.
inline bool loopback_origin(std::string_view base) {
  constexpr std::string_view prefix = "http://127.0.0.1:";
  if (!base.starts_with(prefix)) return false;
  base.remove_prefix(prefix.size());
  if (base.empty() || base.front() == '0') return false;
  unsigned port = 0;
  const auto end = base.data() + base.size();
  const auto parsed = std::from_chars(base.data(), end, port);
  return parsed.ec == std::errc{} && parsed.ptr == end && port >= 1024 && port <= 65535;
}

} // namespace media_test
