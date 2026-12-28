#include "cgpui/media/output.hpp"

namespace cgpui::media {

bool AudioOutput::supports_rate() const { return false; }

Result<void> AudioOutput::rate(float multiplier) {
  if (multiplier != 1.0F) return std::unexpected(Error::unsupported);
  return {};
}

} // namespace cgpui::media
