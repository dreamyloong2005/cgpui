#pragma once

#include "cgpui/platform/platform_window_lifecycle.hpp"

#include <chrono>
#include <cstdint>
#include <optional>

namespace dock_test {

// Native restore coordinates, not screen coordinates or logical client units.
struct NormalPosition {
  std::int32_t left, top, right, bottom;
  friend bool operator==(const NormalPosition&, const NormalPosition&) = default;
};

struct PlacementSample {
  std::optional<cgpui::PlatformWindowDisplayState> native, desktop;
  bool restore_pending = false;
  bool target_bounds = false;
  bool fresh_viewport = false;
  std::optional<NormalPosition> normal_position{};
};

class PlacementSequence {
 public:
  using Clock = std::chrono::steady_clock;
  enum class Action { wait, reload, normalize, passed, failed };
  explicit PlacementSequence(cgpui::PlatformWindowDisplayState target, bool position_available = false);
  Action observe(Clock::time_point now, PlacementSample sample);
  bool checks_position() const;
  bool position_unchanged(std::optional<NormalPosition> current) const;

 private:
  enum class Stage { entering, holding, returning, passed, failed };
  Stage stage_ = Stage::entering;
  cgpui::PlatformWindowDisplayState target_;
  bool check_position_;
  std::optional<NormalPosition> baseline_;
  std::optional<Clock::time_point> since_;
};

} // namespace dock_test
