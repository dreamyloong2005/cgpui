#pragma once

#include "cgpui/media/output.hpp"

#include <string_view>

namespace cgpui::media {

// Windows desktop, cgpui.media-xaudio. Create and destroy on one MTA worker.
// Uses the system default endpoint. No silent fallback if the device fails.
[[nodiscard]] Result<std::unique_ptr<AudioOutput>> open_xaudio(Format format);

// Snapshot active render endpoints on an MTA worker. Labels are for display;
// pass an exact opaque ID to pin playback without default-device fallback.
[[nodiscard]] Result<std::vector<OutputDevice>> xaudio_devices();
[[nodiscard]] Result<std::unique_ptr<AudioOutput>> open_xaudio_device(Format format, std::string_view id);

// Subscribe before taking the initial snapshot. Some MMDevice events have
// no direction and may invalidate the list for a capture-only change.
[[nodiscard]] Result<std::unique_ptr<OutputWatch>> watch_xaudio_devices();

} // namespace cgpui::media
