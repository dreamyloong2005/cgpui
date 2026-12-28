#pragma once

#include <cstdint>

namespace cgpui {

// Elapsed UI-thread intervals for one observed draw. These exclude frame
// acquisition, capture and present; they are not GPU or total frame times.
// A zero interval is valid at the system clock's resolution.
struct UiTimings {
  std::uint64_t build_ns = 0;  // View rendering and tree installation.
  std::uint64_t layout_ns = 0; // Layout and platform tree publication.
  std::uint64_t paint_ns = 0;  // View and element PaintList recording.
  std::uint64_t submit_ns = 0; // Forwarding images and commands to the frame.
  friend bool operator==(const UiTimings&, const UiTimings&) = default;
};

} // namespace cgpui
