#include "session_output_fixture.hpp"

namespace {
using namespace session_output_fixture;

bool replace(bool playing, bool loss) {
  Fixture f;
  auto& [p, s, state] = f;
  CHECK(!s.reopen_output() && s.set_rate(1.5F));
  s.set_volume(0.25F);
  s.set_muted(true);
  s.open("clip", true);
  p.consumed = 320;
  CHECK(f.wait(Phase::playing, 40ms) && p.starts == 1 && state.frame);
  const auto before = state;
  if (loss) {
    p.offline = true;
    CHECK(f.wait(Phase::failed, 40ms) && state.output_lost && state.error == Error::unavailable);
    CHECK(p.released == 1 && !state.wants_play && !s.play());
    p.offline = false;
  } else if (!playing) CHECK(s.pause() && f.wait(Phase::paused, 40ms));
  p.gate = true;
  CHECK(s.reopen_output() && p.entered.try_acquire_for(5s));
  const auto pending = s.status();
  CHECK(!s.reopen_output() && p.released == 1 && !pending.frame && !pending.metrics.played);
  CHECK(pending.generation == before.generation + 1 && pending.source == before.source && pending.position == 40ms);
  p.resume.release();
  CHECK(f.wait(playing ? Phase::playing : Phase::paused, 40ms));
  CHECK(!p.overlap && p.decoders == 1 && p.devices == 2 && p.starts == (playing ? 2u : 1u));
  CHECK(state.source == before.source && state.generation == pending.generation && state.wants_play == playing);
  CHECK(!state.output_lost && !state.error && state.frame && state.frame->pts == 40ms && state.frame != before.frame);
  CHECK(!state.metrics.played && state.metrics.submitted == 960 && state.muted && state.volume == 0.25F);
  CHECK(state.rate_supported && state.rate == 1.5F && p.speed == 1.5F && p.gain == 0);
  CHECK(s.seek(1s) && f.wait(Phase::ended, 1s) && !s.reopen_output());
  CHECK(!s.select_output(factory(p)));
  return true;
}

bool startup() {
  Fixture f;
  auto& [p, s, state] = f;
  p.offline = true;
  s.open("clip", true);
  CHECK(f.wait(Phase::failed) && state.output_lost && state.error == Error::unavailable && !state.wants_play);
  const auto initial = state;
  CHECK(s.reopen_output() && f.wait(Phase::failed) && state.output_lost && p.attempts == 2);
  p.offline = false;
  CHECK(s.reopen_output() && f.wait(Phase::paused) && !state.error && !state.output_lost);
  CHECK(state.source == initial.source && state.generation == initial.generation + 2 && !state.wants_play);
  CHECK(p.decoders == 1 && p.attempts == 3 && p.devices == 1 && !p.starts && state.metrics.submitted == 960);
  return true;
}

bool reject() {
  Probe rejected;
  Fixture f;
  f.s.open("silent");
  CHECK(f.wait(Phase::paused) && !f.s.reopen_output() && !f.p.attempts);
  CHECK(!f.s.select_output(factory(rejected)));
  for (const auto* file : {"missing", "decode", "seek"}) {
    f.s.open(file);
    if (std::string_view(file) == "seek") CHECK(f.wait(Phase::paused) && f.s.seek(0s));
    CHECK(f.wait(Phase::failed) && f.state.error == Error::unavailable && !f.state.output_lost);
    CHECK(!f.s.reopen_output() && !f.s.select_output(factory(rejected)) && f.p.released == f.p.devices);
  }
  return !rejected.attempts;
}

// An unavailable decoder is not a lost endpoint, even if the last
// generation really did lose its endpoint. Never probe a replacement
// while the existing decoder cannot restore the requested position.
bool seek_refused(bool loss) {
  Probe replacement;
  Fixture f;
  auto& [p, s, state] = f;
  s.open("seek", true);
  p.consumed = 320;
  CHECK(f.wait(Phase::playing, 40ms));
  const auto before = state;
  if (loss) {
    p.offline = true;
    CHECK(f.wait(Phase::failed, 40ms) && state.output_lost && p.released == 1);
    CHECK(s.reopen_output());
  } else {
    CHECK(s.select_output(factory(replacement)));
  }
  CHECK(f.wait(Phase::failed, 40ms) && state.error == Error::unavailable && !state.output_lost);
  CHECK(!state.wants_play && !state.frame && !s.reopen_output() && !s.select_output(factory(p)));
  CHECK(state.source == before.source && state.generation == before.generation + 1);
  CHECK(p.decoders == 1 && p.attempts == 1 && p.released == 1 && !replacement.attempts);
  return true;
}
} // namespace

int main() {
  if (!replace(true, false) || !replace(false, false) || !replace(false, true) || !startup() || !reject()) return 1;
  const bool switching = seek_refused(false);
  const bool retrying = seek_refused(true);
  return switching && retrying ? 0 : 1;
}
