#pragma once

#include "cgpui/media/decoder.hpp"

#include <string>

namespace cgpui::media {

enum class HttpRangeAccess { denied, https, loopback_test };

// An application grant, not a user-supplied URL. A single trusted object
// on HTTPS :443 or an explicit unprivileged 127.0.0.1 HTTP fixture.
// No proxy, credentials, cookies, query, redirect or whole-file fallback.
struct HttpRangeGrant {
  HttpRangeAccess access = HttpRangeAccess::denied;
  std::string url;
  std::uint64_t bytes = 0;
  std::string etag;
  std::stop_token revoked;
};

} // namespace cgpui::media
