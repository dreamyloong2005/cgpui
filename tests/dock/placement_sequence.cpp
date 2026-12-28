#include "placement_sequence.hpp"

namespace dock_test {
using State = cgpui::PlatformWindowDisplayState;
using namespace std::chrono_literals;

PlacementSequence::PlacementSequence(State target, bool position_available)
    : target_(target), check_position_(position_available &&
          (target == State::minimized || target == State::maximized)) {}

bool PlacementSequence::checks_position() const { return check_position_; }

bool PlacementSequence::position_unchanged(std::optional<NormalPosition> current) const {
  return check_position_ && baseline_ && current == baseline_;
}

PlacementSequence::Action PlacementSequence::observe(Clock::time_point now, PlacementSample sample) {
  const auto stable = [&](bool matches, auto duration) {
    if (!matches) since_.reset();
    else if (!since_) since_ = now;
    return since_ && now - *since_ >= duration;
  };
  const bool at_target = sample.native == target_ && sample.desktop == target_;
  switch (stage_) {
    case Stage::entering:
      if (sample.restore_pending) break;
      if (!stable(at_target, 150ms)) return Action::wait;
      if (check_position_) {
        if (!sample.normal_position) break;
        baseline_ = sample.normal_position;
      }
      stage_ = target_ == State::normal ? Stage::returning : Stage::holding;
      since_.reset();
      return Action::reload;
    case Stage::holding:
      // Cover more than one 750 ms Workspace polling period. Neither a
      // dropped request nor a spontaneous restore counts as a successful hold.
      if (!sample.restore_pending || !at_target || sample.target_bounds) break;
      if (check_position_ && !position_unchanged(sample.normal_position)) break;
      if (!stable(true, 900ms)) return Action::wait;
      stage_ = Stage::returning;
      since_.reset();
      return Action::normalize;
    case Stage::returning: {
      const bool normal = sample.native == State::normal && sample.desktop == State::normal;
      if (!stable(normal && !sample.restore_pending && sample.target_bounds &&
                  sample.fresh_viewport, 250ms)) return Action::wait;
      stage_ = Stage::passed;
      return Action::passed;
    }
    case Stage::passed: return Action::passed;
    case Stage::failed: return Action::failed;
  }
  stage_ = Stage::failed;
  return Action::failed;
}

} // namespace dock_test
