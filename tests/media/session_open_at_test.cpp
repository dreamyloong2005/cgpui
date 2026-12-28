#include "session_output_fixture.hpp"

namespace {
using namespace session_output_fixture;

bool start_paused() {
  Fixture f;
  auto& [p, s, state] = f;
  s.set_muted(true);
  s.open("clip", true);
  CHECK(f.wait(Phase::playing) && state.frame && p.starts == 1);
  const auto initial = state;
  CHECK(!s.open_at({}, 375ms) && !s.open_at("clip", -1us));
  CHECK(s.status().generation == initial.generation && p.decoders == 1);
  CHECK(s.open_at("clip", 375ms) && f.wait(Phase::paused, 375ms));
  CHECK(state.source != initial.source && state.generation > initial.generation);
  CHECK(state.muted && !state.wants_play && !state.needs_poll());
  CHECK(state.frame && state.frame->pts == 375ms && state.frame != initial.frame);
  CHECK(!p.overlap && p.decoders == 2 && p.starts == 1 && p.devices == 2 && p.released == 1);
  CHECK(s.play());
  p.consumed = 80;
  CHECK(f.wait(Phase::playing, 385ms) && state.metrics.played == 80 && p.starts == 2);
  CHECK(s.pause() && f.wait(Phase::paused, 385ms));
  CHECK(s.open_at("silent", 825ms) && f.wait(Phase::paused, 825ms));
  CHECK(state.frame && state.frame->pts == 825ms && p.devices == 2 && p.released == 2);
  CHECK(s.open_at("clip", 1s) && f.wait(Phase::ended, 1s));
  CHECK(!state.frame && !state.metrics.submitted && p.starts == 2);
  return true;
}

bool reject_and_retry() {
  Fixture f;
  auto& [p, s, state] = f;
  // Invalid targets must not acquire an endpoint. format() determines
  // the duration; the test decoder itself accepts out-of-bounds seeks.
  CHECK(s.open_at("clip", 1s + 1us) && f.wait(Phase::failed));
  CHECK(state.error == Error::seek && !state.output_lost && !p.attempts);
  CHECK(s.open_at("seek", 375ms) && f.wait(Phase::failed));
  CHECK(state.error == Error::unavailable && !state.output_lost && !p.attempts);
  CHECK(!s.reopen_output() && !state.wants_play && !state.frame);
  CHECK(s.open_at("seek", 0s) && f.wait(Phase::paused) && p.devices == 1);
  p.offline = true;
  CHECK(s.open_at("clip", 375ms) && f.wait(Phase::failed, 375ms));
  CHECK(state.error == Error::unavailable && state.output_lost && !state.wants_play);
  CHECK(state.format.duration == 1s && p.released == 1 && p.attempts == 2);
  const auto source = state.source;
  p.offline = false;
  CHECK(s.reopen_output() && f.wait(Phase::paused, 375ms));
  CHECK(state.source == source && state.frame && state.frame->pts == 375ms);
  CHECK(p.decoders == 4 && p.attempts == 3 && !p.overlap && !p.starts);
  return true;
}

bool interrupt(bool replace) {
  Fixture f;
  auto& [p, s, state] = f;
  p.gate = true;
  CHECK(s.open_at("clip", 375ms) && p.entered.try_acquire_for(5s));
  const auto pending = s.status();
  const bool accepted = s.suspend();
  p.resume.release();
  // Do not expose position > duration while the format is still unknown.
  CHECK(pending.phase == Phase::opening && !pending.format.duration.count() && pending.position == 0s);
  CHECK(accepted && f.wait(Phase::suspended) && p.released == 1 && !state.frame);
  if (replace) {
    s.open("clip");
    CHECK(!s.resume() && f.wait(Phase::paused));
  } else {
    CHECK(s.resume() && f.wait(Phase::paused, 375ms));
  }
  CHECK((state.source != pending.source) == replace && state.generation > pending.generation);
  CHECK(state.frame && state.frame->pts == state.position && !state.wants_play);
  CHECK(p.decoders == 2 && p.devices == 2 && !p.starts && !p.overlap);
  return true;
}
} // namespace

int main() {
  return start_paused() && reject_and_retry() && interrupt(false) && interrupt(true) ? 0 : 1;
}
