#pragma once

#include "cgpui/media/output.hpp"

#include <string_view>

namespace cgpui::media {

// Linux, cgpui.media-pulse. Uses the current PulseAudio server's default
// sink. Call status() regularly on the owner worker to pump the stream.
// Reports server consumption, not a calibrated speaker or display clock.
[[nodiscard]] Result<std::unique_ptr<AudioOutput>> open_pulse(Format format);

// The following functions require cgpui.media-pulse-devices.
// Worker-only snapshot. IDs are PulseAudio sink names on the current
// server, not sink indices or descriptions. Enumeration opens no stream.
[[nodiscard]] Result<std::vector<OutputDevice>> pulse_devices();

// Pin an explicit sink across resets and stream rebuilds. A missing sink
// is an error; use open_pulse instead for the server's default routing.
[[nodiscard]] Result<std::unique_ptr<AudioOutput>> open_pulse_device(Format format, std::string_view id);

// Subscribe before taking the initial snapshot. Sink or server events
// invalidate that snapshot; refresh it after wait() reports a change.
[[nodiscard]] Result<std::unique_ptr<OutputWatch>> watch_pulse_devices();

} // namespace cgpui::media
