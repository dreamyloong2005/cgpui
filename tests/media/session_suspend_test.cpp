#include "session_output_fixture.hpp"

namespace {
using namespace session_output_fixture;

bool round_trip(bool playing) {
  Probe other;
  Fixture f;
  auto& [p, s, state] = f;
  CHECK(!s.suspend() && !s.resume());
  s.open("clip", true);
  p.consumed = 320;
  CHECK(f.wait(Phase::playing, 40ms) && state.frame);
  if (!playing) CHECK(s.pause() && f.wait(Phase::paused, 40ms));
  const auto source = state.source, generation = state.generation;
  std::weak_ptr<const VideoFrame> picture = state.frame;
  CHECK(!s.resume() && s.suspend() && !s.suspend());
  CHECK(s.presentation_changed(state) && f.wait(Phase::suspended, 40ms));
  CHECK(state.source == source && state.generation > generation && state.wants_play == playing);
  CHECK(!state.frame && picture.expired() && !state.metrics.played && !state.metrics.submitted);
  CHECK(!state.needs_poll() && p.released == 1 && p.starts == 1);
  CHECK(!s.play() && !s.pause() && !s.seek(500ms) && !s.reopen_output() && !s.select_output(factory(other)));
  s.set_volume(0.25F);
  s.set_muted(true);
  CHECK(s.set_rate(1.5F) && s.presentation_changed(state));
  const auto idle = s.status();
  CHECK(idle.phase == Phase::suspended && idle.wants_play == playing && !idle.needs_poll());
  CHECK(idle.muted && idle.rate == 1.5F && idle.volume == 0.25F && idle.generation == state.generation);
  CHECK(p.attempts == 1 && s.resume() && !s.resume());
  CHECK(f.wait(playing ? Phase::playing : Phase::paused, 40ms));
  CHECK(state.source == source && state.generation > idle.generation && state.wants_play == playing);
  CHECK(!state.metrics.played && state.metrics.submitted == 960 && state.frame && state.frame->pts == 40ms);
  CHECK(!p.overlap && !other.attempts && p.decoders == 1 && p.devices == 2 && p.attempts == 2);
  CHECK(p.gain == 0 && p.speed == 1.5F && p.starts == (playing ? 2u : 1u));
  s.set_muted(false);
  CHECK(f.wait(state.phase, 40ms) && p.gain == 0.25F);
  CHECK(s.seek(1s) && f.wait(Phase::ended, 1s) && !s.suspend() && !s.resume());
  return true;
}

bool lost_output() {
  Probe chosen;
  Fixture f;
  auto& [original, s, state] = f;
  s.open("clip", true);
  CHECK(f.wait(Phase::playing) && s.select_output(factory(chosen)) && f.wait(Phase::playing));
  chosen.consumed = 80;
  CHECK(f.wait(Phase::playing, 10ms));
  const auto source = state.source;
  CHECK(s.suspend() && f.wait(Phase::suspended, 10ms) && chosen.released == 1);
  chosen.offline = true;
  CHECK(s.resume() && f.wait(Phase::failed, 10ms));
  CHECK(state.error == Error::unavailable && state.output_lost && !state.wants_play && !state.frame);
  CHECK(!s.suspend() && !s.resume() && chosen.attempts == 2 && original.attempts == 1);
  chosen.offline = false;
  CHECK(s.reopen_output() && f.wait(Phase::paused, 10ms));
  CHECK(state.source == source && !state.wants_play && !state.output_lost && !state.error);
  CHECK(state.frame && state.frame->pts == 10ms && original.decoders == 1 && original.attempts == 1);
  CHECK(!chosen.overlap && chosen.attempts == 3 && chosen.starts == 1);
  return true;
}

enum class Action { resume, replace, close };

// Prevent the worker from observing the intermediate generation. Even if
// the blocked factory eventually succeeds, its device must never start.
bool supersede(Action action) {
  Fixture f;
  auto& [p, s, state] = f;
  p.gate = true;
  // This clip can start normally but cannot seek, even to zero. A
  // cancelled initial open must not turn into a seek on quick resume.
  s.open(action == Action::resume ? "seek" : "clip", true);
  CHECK(p.entered.try_acquire_for(5s));
  const auto opening = s.status();
  const bool accepted = s.suspend() && !s.suspend();
  const auto pending = s.status();
  bool resumed = false;
  if (action == Action::resume) resumed = s.resume();
  else if (action == Action::replace) s.open("next");
  else s.close();
  const auto latest = s.status();
  p.resume.release();
  CHECK(opening.phase == Phase::opening && accepted && pending.phase == Phase::suspending);
  CHECK(pending.generation > opening.generation && pending.needs_poll() && !pending.frame);
  CHECK(latest.generation > pending.generation && !s.resume());
  if (action == Action::close) {
    CHECK(latest.phase == Phase::closed && !latest.source && !latest.wants_play);
    // A new silent clip is a barrier: destruction must precede its publication.
    s.open("silent");
    CHECK(f.wait(Phase::paused) && p.attempts == 1 && p.devices == p.released && !p.starts);
  } else {
    CHECK(resumed == (action == Action::resume));
    CHECK(f.wait(resumed ? Phase::playing : Phase::paused));
    CHECK(state.source == latest.source && (state.source == opening.source) == resumed);
    CHECK(state.generation == latest.generation && state.wants_play == resumed && state.frame);
    CHECK(p.decoders == 2 && p.attempts == 2 && p.devices == 2 && p.released == 1);
    CHECK(!p.overlap && p.starts == unsigned(resumed));
  }
  return true;
}

bool silent() {
  Fixture f;
  auto& [p, s, state] = f;
  s.open("silent");
  CHECK(f.wait(Phase::paused) && s.seek(250ms) && f.wait(Phase::paused, 250ms));
  CHECK(s.suspend() && f.wait(Phase::suspended, 250ms) && !state.frame && !state.needs_poll());
  CHECK(s.resume() && f.wait(Phase::paused, 250ms) && state.frame && state.frame->pts == 250ms);
  CHECK(s.suspend() && f.wait(Phase::suspended, 250ms));
  const auto source = state.source;
  s.open("silent");
  CHECK(!s.resume() && f.wait(Phase::paused) && state.source != source && state.frame && state.frame->pts == 0ms);
  CHECK(p.decoders == 2 && !p.attempts);
  return true;
}

bool buffering() {
  Fixture f;
  auto& [p, s, state] = f;
  s.open("clip", true);
  CHECK(f.wait(Phase::playing));
  const auto source = state.source;
  p.gate = true;
  p.fail_once = true;
  CHECK(s.reopen_output() && p.entered.try_acquire_for(5s));
  const bool accepted = s.status().phase == Phase::buffering && s.suspend();
  p.resume.release();
  CHECK(accepted && f.wait(Phase::suspended) && !state.output_lost && !state.error);
  CHECK(state.source == source && state.wants_play && p.released == 1 && p.attempts == 2);
  CHECK(s.resume() && f.wait(Phase::playing) && state.source == source && state.frame);
  CHECK(!p.overlap && p.starts == 2 && p.decoders == 1 && p.attempts == 3);
  return true;
}

bool opening() {
  Fixture f;
  auto& [p, s, state] = f;
  p.gate = true;
  s.open("seek", true);
  CHECK(p.entered.try_acquire_for(5s));
  const auto initial = s.status();
  const bool accepted = s.suspend();
  p.resume.release();
  CHECK(accepted && f.wait(Phase::suspended) && !state.needs_poll() && !state.frame);
  CHECK(!state.format.duration.count() && state.source == initial.source && state.wants_play);
  CHECK(p.attempts == 1 && p.released == 1 && !p.starts);
  CHECK(s.resume() && f.wait(Phase::playing) && state.source == initial.source);
  CHECK(state.frame && state.format.duration == 1s && p.decoders == 2 && p.attempts == 2);
  CHECK(!p.overlap && p.starts == 1);
  return true;
}
} // namespace

int main() {
  if (!round_trip(true) || !round_trip(false) || !lost_output() || !silent() || !buffering() || !opening()) return 1;
  for (auto action : {Action::resume, Action::replace, Action::close})
    if (!supersede(action)) return 1;
  return 0;
}
