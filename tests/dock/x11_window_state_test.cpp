#include "../../examples/dock/x11_window_state.hpp"

#include <array>
#include <initializer_list>

int main() {
  using namespace lab::dock::x11;
  using State = cgpui::PlatformWindowDisplayState;
  constexpr StateAtoms keys{11, 12, 13, 14};
  // An unviewable parent hides the client even without a WM state property.
  if (classify_state(false, {}, {})) return 1;
  if (classify_state(true, {}, {}) != State::normal) return 2;
  for (const auto axis : {keys.horizontal, keys.vertical})
    if (classify_state(true, keys, std::array{axis}) != State::maximized) return 3;
  constexpr std::array full{keys.horizontal, keys.fullscreen, keys.vertical};
  if (classify_state(true, keys, full) != State::fullscreen ||
      classify_state(false, keys, full)) return 4;
  constexpr std::array hidden{keys.fullscreen, keys.hidden};
  if (classify_state(true, keys, hidden) != State::minimized) return 5;
  // Restoring can leave unrelated atoms in place or remove the property.
  if (classify_state(true, keys, std::array<std::uint32_t, 1>{99}) != State::normal ||
      classify_state(true, keys, {}) != State::normal) return 6;
  if (classify_state(true, keys, std::array<std::uint32_t, 1>{0})) return 7;
  if (classify_state(true, keys, std::array{keys.hidden, keys.fullscreen}) != State::minimized) return 8;
  if (classify_state(true, keys, std::array{keys.hidden, 0U})) return 9;
  if (classify_state(false, keys, hidden) != State::minimized) return 10;
  constexpr auto both = MaximizePolicy::both_axes;
  for (const auto axis : {keys.horizontal, keys.vertical})
    if (classify_state(true, keys, std::array{axis, axis}, both)) return 11;
  if (classify_state(true, keys, std::array{keys.vertical, keys.horizontal}, both) != State::maximized ||
      classify_state(true, keys, full, both) != State::fullscreen ||
      classify_state(false, keys, hidden, both) != State::minimized ||
      classify_state(true, keys, {}, both) != State::normal) return 12;
  return 0;
}
