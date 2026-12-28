#pragma once

#include "cgpui/media/decoder.hpp"

#include <functional>
#include <span>
#include <string>
#include <string_view>

namespace cgpui::media {

// A host transport scoped to ONE authorized, immutable object. It must
// enforce the origin, TLS, no redirects, finite timeouts and cancellation.
// Send Range: bytes=first-(first+destination.size()-1) and If-Match: etag.
// Do not retain the span or view. Return the actual response metadata.
struct RangeReply {
  unsigned status = 0;
  std::uint64_t first = 0, last = 0, total = 0; // Content-Range, inclusive
  std::size_t written = 0;
  std::string etag;
  bool identity_encoding = false;
};

using ReadRange = std::function<Result<RangeReply>(
    std::uint64_t first, std::span<std::uint8_t> destination, std::string_view etag, std::stop_token stop)>;

struct RangeGrant {
  bool authorized = false;
  std::uint64_t bytes = 0;
  std::string etag; // Strong, quoted ASCII validator; not a credential.
  ReadRange read;
  std::stop_token revoked; // Optional, interrupts in-flight reads and invalidates cached bytes.
};

} // namespace cgpui::media
