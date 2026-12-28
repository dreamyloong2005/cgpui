#pragma once

#include "cgpui/media/output.hpp"

namespace cgpui::media {

// macOS HAL output. Resolve the default once per open, or pin an exact
// UTF-8 device UID from coreaudio_devices(). Never fall back to a different
// device. Consumption is measured at the render callback, before speaker
// latency. Rate conversion can change pitch.
[[nodiscard]] Result<std::unique_ptr<AudioOutput>> open_coreaudio(Format format);
[[nodiscard]] Result<std::unique_ptr<AudioOutput>> open_coreaudio_device(Format format, std::string_view id);

} // namespace cgpui::media
