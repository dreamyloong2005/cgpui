#pragma once

#include "cgpui/platform/platform_window_lifecycle.hpp"

#include <cstdint>
#include <optional>
#include <span>

namespace lab::dock::x11 {

struct StateAtoms {
  std::uint32_t hidden{}, fullscreen{}, horizontal{}, vertical{};
};

enum class MaximizePolicy { either_axis, both_axes };

// Only an ordinary viewable window can be moved or saved. Even a WM that
// owns just one axis must not receive a simultaneous position/size change.
constexpr std::optional<cgpui::PlatformWindowDisplayState> classify_state(
    bool viewable, StateAtoms keys, std::span<const std::uint32_t> states,
    MaximizePolicy policy = MaximizePolicy::either_axis) {
  using State = cgpui::PlatformWindowDisplayState;
  auto result = State::normal;
  bool horizontal = false, vertical = false;
  for (const auto atom : states) {
    if (!atom) return {};
    if (atom == keys.hidden) result = State::minimized;
    else if (atom == keys.fullscreen && result != State::minimized) result = State::fullscreen;
    else if (atom == keys.horizontal) horizontal = true;
    else if (atom == keys.vertical) vertical = true;
  }
  // An unmapped parent, including during reparenting, is not evidence
  // that this client was minimized. Only the WM can report hidden state.
  if (!viewable && result != State::minimized) return {};
  if (result == State::normal && (horizontal || vertical)) {
    // A partial maximize prevents placement but cannot certify a full one.
    if (policy == MaximizePolicy::both_axes && !(horizontal && vertical)) return {};
    return State::maximized;
  }
  return result;
}

} // namespace lab::dock::x11
