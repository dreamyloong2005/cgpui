#include "cgpui/media/http_wave.hpp"

#include "../http_grant_internal.hpp"
#include "cgpui/media/range_wave.hpp"

#include <utility>

namespace cgpui::media {

Result<std::unique_ptr<Decoder>> open_http_wave(HttpWaveGrant grant, std::stop_token stop) {
  auto source = http_range::authorize(std::move(grant), http_range::Content::wave, stop);
  if (!source) return std::unexpected(source.error());
  return open_range_wave(std::move(*source), stop);
}

} // namespace cgpui::media
