#pragma once

#include "cgpui/media/output.hpp"

namespace cgpui::media {

// macOS, cgpui.media-coreaudio-devices. Worker-only snapshot of live output
// devices. IDs are opaque UTF-8 HAL device UIDs, not transient AudioObjectIDs.
// Enumeration does not open a stream or change the default output.
[[nodiscard]] Result<std::vector<OutputDevice>> coreaudio_devices();

// Subscribe before enumerating. A hardware list or default output change
// invalidates the snapshot, including list events for input-only devices.
// Not a per-device rename listener or a command to reroute playback.
[[nodiscard]] Result<std::unique_ptr<OutputWatch>> watch_coreaudio_devices();

} // namespace cgpui::media
