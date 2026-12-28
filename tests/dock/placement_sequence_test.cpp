#include "placement_sequence.hpp"

#include <iostream>

namespace {
using State = cgpui::PlatformWindowDisplayState;
using namespace dock_test;
using namespace std::chrono_literals;
using Action = PlacementSequence::Action;
constexpr auto start = PlacementSequence::Clock::time_point{};
#define CHECK(x) do { if (!(x)) { std::cerr << __LINE__ << ": " #x "\n"; return false; } } while (false)

bool restore_position(PlacementSequence steps, PlacementSample held) {
  CHECK(steps.position_unchanged(held.normal_position) && !steps.position_unchanged({}));
  CHECK(steps.observe(start + 450ms, held) == Action::wait);
  for (auto changed : {NormalPosition{-1199, 20, -799, 320}, NormalPosition{-1200, 20, -800, 321}}) {
    auto shifted = steps;
    held.normal_position = changed;
    CHECK(!steps.position_unchanged(changed));
    CHECK(shifted.observe(start + 1350ms, held) == Action::failed);
  }
  held.normal_position.reset();
  CHECK(steps.observe(start + 1350ms, held) == Action::failed);
  return true;
}

bool roundtrip(State target, bool available) {
  PlacementSequence steps(target, available);
  const bool required = available && (target == State::minimized || target == State::maximized);
  CHECK(steps.checks_position() == required && !steps.position_unchanged({}));
  PlacementSample initial{target, target};
  // A cached or partial WM transition cannot authorize reload.
  CHECK(steps.observe(start, initial) == Action::wait);
  CHECK(steps.observe(start + 200ms, {{}, target}) == Action::wait);
  CHECK(steps.observe(start + 250ms, initial) == Action::wait);
  if (required) {
    auto missing = steps;
    CHECK(missing.observe(start + 400ms, initial) == Action::failed);
    initial.normal_position = NormalPosition{-1200, 20, -800, 320};
  }
  CHECK(steps.observe(start + 400ms, initial) == Action::reload);
  if (target != State::normal) {
    const PlacementSample held{target, target, true, false, false, initial.normal_position};
    if (required) CHECK(restore_position(steps, held));
    CHECK(steps.observe(start + 450ms, held) == Action::wait);
    CHECK(steps.observe(start + 1200ms, held) == Action::wait);
    CHECK(steps.observe(start + 1350ms, held) == Action::normalize);
    CHECK(steps.observe(start + 1400ms, held) == Action::wait);
  }
  const PlacementSample ready{State::normal, State::normal, false, true, true};
  auto now = start + 2s;
  for (int i = 0; i < 5; ++i) {
    auto stale = ready;
    if (i == 0) stale.restore_pending = true;
    if (i == 1) stale.native = State::minimized;
    if (i == 2) stale.desktop.reset();
    if (i == 3) stale.target_bounds = false;
    if (i == 4) stale.fresh_viewport = false;
    CHECK(steps.observe(now, ready) == Action::wait);
    CHECK(steps.observe(now + 300ms, stale) == Action::wait);
    now += 500ms;
  }
  CHECK(steps.observe(now, ready) == Action::wait);
  CHECK(steps.observe(now + 250ms, ready) == Action::passed);
  return true;
}

bool rejected_hold(PlacementSample invalid) {
  constexpr auto target = State::maximized;
  PlacementSequence steps(target);
  CHECK(steps.observe(start, {target, target}) == Action::wait);
  CHECK(steps.observe(start + 200ms, {target, target}) == Action::reload);
  CHECK(steps.observe(start + 250ms, {target, target, true}) == Action::wait);
  CHECK(steps.observe(start + 1500ms, invalid) == Action::failed);
  CHECK(steps.observe(start + 2s, {target, target, true}) == Action::failed);
  return true;
}

} // namespace

int main() {
  for (auto state : {State::normal, State::minimized, State::maximized, State::fullscreen})
    if (!roundtrip(state, false) || !roundtrip(state, true)) return 1;
  if (!rejected_hold({State::maximized, State::maximized}) ||
      !rejected_hold({State::maximized, State::maximized, true, true}) ||
      !rejected_hold({State::maximized, State::normal, true}) ||
      !rejected_hold({{}, State::maximized, true})) return 2;
  return 0;
}
