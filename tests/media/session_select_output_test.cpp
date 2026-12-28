#include "session_output_fixture.hpp"

namespace {
using namespace session_output_fixture;

bool switch_device(bool playing) {
  Probe chosen;
  Fixture f;
  auto& [original, s, state] = f;
  CHECK(!s.select_output(factory(chosen)));
  s.set_muted(true);
  s.set_volume(0.25F);
  CHECK(s.set_rate(1.5F));
  s.open("clip", true);
  original.consumed = 320;
  CHECK(f.wait(Phase::playing, 40ms));
  if (!playing) CHECK(s.pause() && f.wait(Phase::paused, 40ms));
  const auto before = state;
  CHECK(!s.select_output({}) && s.status().generation == before.generation);
  chosen.gate = true;
  CHECK(s.select_output(factory(chosen)) && chosen.entered.try_acquire_for(5s));
  const auto pending = s.status();
  const bool retired = original.released == 1 && !chosen.devices;
  chosen.resume.release();
  CHECK(retired && pending.phase == Phase::buffering && !pending.frame && !pending.metrics.played);
  CHECK(pending.position == 40ms && pending.wants_play == playing && pending.source == before.source);
  CHECK(pending.generation == before.generation + 1 && f.wait(before.phase, 40ms));
  CHECK(state.source == before.source && state.generation == pending.generation && state.wants_play == playing);
  CHECK(state.frame && state.frame != before.frame && state.frame->pts == 40ms);
  CHECK(state.muted && state.volume == 0.25F && state.rate == 1.5F && chosen.speed == 1.5F && chosen.gain == 0);
  CHECK(!state.metrics.played && state.metrics.submitted == 960 && chosen.starts == unsigned(playing));
  CHECK(s.reopen_output() && f.wait(before.phase, 40ms));
  CHECK(chosen.attempts == 2 && chosen.released == 1 && chosen.starts == (playing ? 2u : 0u));
  CHECK(original.decoders == 1 && original.attempts == 1 && original.starts == 1);
  s.open("next");
  CHECK(f.wait(Phase::paused) && state.source != before.source && state.frame && state.frame->pts == 0ms);
  CHECK(original.decoders == 2 && original.attempts == 1 && chosen.attempts == 3 && !chosen.overlap);
  return true;
}

bool no_fallback() {
  Probe unavailable, alternate;
  Fixture f;
  auto& [original, s, state] = f;
  s.open("clip", true);
  original.consumed = 320;
  CHECK(f.wait(Phase::playing, 40ms));
  const auto before = state;
  unavailable.offline = true;
  CHECK(s.select_output(factory(unavailable)) && f.wait(Phase::failed, 40ms));
  CHECK(state.error == Error::unavailable && state.output_lost && !state.wants_play && !state.frame);
  CHECK(!s.play() && s.reopen_output() && f.wait(Phase::failed, 40ms));
  CHECK(state.source == before.source && state.generation == before.generation + 2 && state.output_lost);
  CHECK(unavailable.attempts == 2 && !unavailable.devices && original.attempts == 1 && original.released == 1);
  unavailable.offline = false;
  CHECK(s.reopen_output() && f.wait(Phase::paused, 40ms) && !state.wants_play && !state.output_lost);
  CHECK(unavailable.attempts == 3 && unavailable.devices == 1 && !unavailable.starts);
  unavailable.offline = true;
  CHECK(s.reopen_output() && f.wait(Phase::failed, 40ms) && state.output_lost);
  CHECK(s.select_output(factory(alternate)) && f.wait(Phase::paused, 40ms));
  CHECK(alternate.attempts == 1 && !alternate.starts && state.source == before.source);
  CHECK(original.decoders == 1 && original.attempts == 1 && !state.error && !state.output_lost);
  return true;
}

// The selected factory is already executing when a newer generation wins.
// Neither a late device nor a late refusal may start the old transport.
bool supersede(bool new_source, bool late_failure) {
  Probe chosen, rejected;
  Fixture f;
  auto& [original, s, state] = f;
  s.open("clip", true);
  CHECK(f.wait(Phase::playing));
  const auto before = state;
  chosen.gate = true;
  chosen.fail_once = late_failure;
  CHECK(s.select_output(factory(chosen)) && chosen.entered.try_acquire_for(5s));
  const bool refused = !s.select_output(factory(rejected));
  if (new_source) s.open("replacement");
  else CHECK(s.seek(375ms) && s.pause());
  const auto pending = s.status();
  chosen.resume.release();
  CHECK(refused && pending.generation == before.generation + 2 && !pending.frame && !pending.wants_play);
  CHECK((pending.source != before.source) == new_source);
  const auto target = new_source ? 0ms : 375ms;
  CHECK(f.wait(Phase::paused, target) && state.source == pending.source && state.generation == pending.generation);
  CHECK(!state.error && !state.output_lost && state.frame && state.frame->pts == target && !state.wants_play);
  CHECK(state.metrics.stale && !state.metrics.played && state.metrics.submitted == 960);
  CHECK(original.decoders == (new_source ? 2u : 1u) && original.attempts == 1 && original.released == 1);
  CHECK(!chosen.starts && !chosen.overlap && chosen.devices == chosen.released + 1 && !rejected.attempts);
  CHECK(s.reopen_output() && f.wait(Phase::paused, target) && !rejected.attempts && original.attempts == 1);
  CHECK(s.play() && f.wait(Phase::playing, target) && chosen.starts == 1);
  return true;
}
} // namespace

int main() {
  if (!switch_device(false) || !switch_device(true) || !no_fallback()) return 1;
  for (bool new_source : {false, true})
    for (bool late_failure : {false, true})
      if (!supersede(new_source, late_failure)) return 1;
  return 0;
}
