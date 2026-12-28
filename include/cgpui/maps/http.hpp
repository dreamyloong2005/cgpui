#pragma once

#include "cgpui/maps/tiles.hpp"

#include <memory>

namespace cgpui::maps {

enum class TileAccess { denied, https, loopback_test };

// Application-provided grant for one trusted prefix, never a data-driven URL.
// The caller must have permission to request, display and refresh these tiles.
struct HttpGrant {
  std::string prefix;
  std::string attribution;
  unsigned cache_seconds = 0; // required, 1..86400; no persistent storage
  TileAccess access = TileAccess::denied;
  bool prefetch = false; // allow one extra ring of neighbouring tiles
};

// GET <prefix>z/x/y.png. A grant accepts either https://host/path/ on 443
// or, for local fixtures only, http://127.0.0.1:port/path/. No credentials,
// redirects, proxy, DNS lookup during construction, or automatic retry.
// Invalid grants throw invalid_argument. Responses must permit the lifetime.
class HttpSource final : public TileSource {
 public:
  explicit HttpSource(HttpGrant grant);
  [[nodiscard]] std::expected<DecodedImageBitmap, std::string>
  load(TileId id, std::stop_token stop) const override;
  [[nodiscard]] std::string attribution() const override;
  [[nodiscard]] TilePolicy policy() const override;

 private:
  struct Config;
  std::shared_ptr<const Config> config_;
};

} // namespace cgpui::maps
