#include "session_host.hpp"

namespace {
using namespace range_session_fixture;

bool start_cost(bool direct) {
  Host host;
  fake::Probe probe;
  MediaSession session([&](const auto&, auto stop) { return host.open(false, stop); }, fake::factory(probe));
  if (direct) {
    CHECK(session.open_at("one", 6s));
  } else {
    session.open("one");
    CHECK(until([&] { return session.status().phase == Phase::paused; }));
    CHECK(session.seek(6s));
  }
  CHECK(until([&] { return session.status().phase == Phase::paused; }));
  const auto ready = session.status();
  CHECK(!host.bad && host.opens == 1 && host.at_six == 1 && host.reads == (direct ? 2u : 3u));
  CHECK(host.transferred == 44 + (direct ? 65536 : 131072));
  CHECK(ready.position == 6s && ready.metrics.submitted && !ready.metrics.played && !probe.starts);
  CHECK(std::ranges::any_of(ready.waveform, [](Peak p) { return p.high == 7; }));
  CHECK(std::ranges::any_of(ready.waveform, [](Peak p) { return p.high == 1; }) == !direct);
  return true;
}

bool reapprove(MediaSession& session, const Playback& idle, Host& host, fake::Probe& probe) {
  const auto reads = host.reads.load();
  const auto retired = host.revoke.get_token();
  // Reusing the alias does not grant access or re-enable the old token.
  CHECK(session.open_at("one", idle.position));
  CHECK(until([&] { return session.status().phase == Phase::failed; }));
  const auto refused = session.status();
  CHECK(refused.source != idle.source && refused.error == Error::cancelled && !refused.output_lost);
  CHECK(!refused.frame && refused.waveform.empty() && !refused.position.count());
  CHECK(host.opens == 2 && host.reads == reads && probe.attempts == 1);

  // The previous open has finished. Issue a distinct grant for exactly
  // the same immutable object and keep the original cancellation intact.
  host.revoke = std::stop_source{};
  probe.offline = false;
  CHECK(session.open_at("one", idle.position));
  CHECK(until([&] { return session.status().phase == Phase::paused; }));
  const auto back = session.status();
  CHECK(retired.stop_requested() && !host.revoke.stop_requested());
  CHECK(back.source != idle.source && back.source != refused.source && back.generation > refused.generation);
  CHECK(back.position == 6s && !back.wants_play && !back.error && !back.output_lost && !back.needs_poll());
  CHECK(back.metrics.submitted && !back.metrics.played && !back.metrics.stale);
  CHECK(host.opens == 3 && host.reads == reads + 2 && host.at_six == 2); // Header, then the 6s window.
  CHECK(probe.attempts == 2 && probe.devices == 2 && !probe.starts);
  CHECK(std::ranges::any_of(back.waveform, [](Peak p) { return p.high == 7; }));
  CHECK(std::ranges::none_of(back.waveform, [](Peak p) { return p.high == 1; }));
  return true;
}

enum class Interrupt {
  seek, replace, close, revoke, destroy, suspend, suspend_play, suspend_revoke, suspend_revoke_offline
};

bool background(MediaSession& session, const Playback& pending, Host& host, fake::Probe& probe, Interrupt action) {
  const bool play = action == Interrupt::suspend_play;
  const bool revoke = action == Interrupt::suspend_revoke || action == Interrupt::suspend_revoke_offline;
  if (play) CHECK(session.play()); // Accepted while the old read is blocked, not yet applied.
  const auto reads = host.reads.load();
  CHECK(session.suspend() && !session.suspend());
  CHECK(until([&] { return session.status().phase == Phase::suspended; }));
  const auto idle = session.status();
  CHECK(idle.generation > pending.generation && idle.source == pending.source && idle.position == 6s);
  CHECK(idle.wants_play == play && !idle.needs_poll() && !idle.error && !idle.metrics.submitted);
  CHECK(std::ranges::none_of(idle.waveform, [](Peak p) { return p.high == 7; }));
  CHECK(probe.released == 1 && !probe.starts && host.interrupted == 1 && host.reads == reads && host.at_six == 1);
  if (revoke) CHECK(host.revoke.request_stop());
  probe.offline = action == Interrupt::suspend_revoke_offline;
  CHECK(session.resume() && !session.resume());
  const auto expected = revoke ? Phase::failed : (play ? Phase::playing : Phase::paused);
  CHECK(until([&] { return session.status().phase == expected; }));
  const auto ready = session.status();
  CHECK(ready.generation > idle.generation && ready.source == idle.source && ready.position == 6s && host.opens == 1);
  if (revoke) {
    CHECK(ready.error == Error::cancelled && !ready.output_lost && !ready.metrics.submitted);
    CHECK(probe.attempts == 1 && probe.devices == 1 && probe.released == 1);
    CHECK(!ready.wants_play && !ready.needs_poll() && !session.reopen_output());
    CHECK(host.reads == reads && !probe.starts);
    CHECK(std::ranges::none_of(ready.waveform, [](Peak p) { return p.high == 7; }));
    CHECK(reapprove(session, idle, host, probe));
  } else {
    // Re-read the cancelled window. A cache hit from the late callback is not success.
    CHECK(host.reads == reads + 1 && host.at_six == 2 && probe.devices == 2 && probe.starts == (play ? 1u : 0u));
    CHECK(ready.wants_play == play && !ready.error && ready.metrics.submitted && !ready.metrics.played);
    CHECK(std::ranges::any_of(ready.waveform, [](Peak p) { return p.high == 7; }));
  }
  return true;
}

bool exercise(Interrupt action) {
  Host host;
  fake::Probe probe;
  {
    MediaSession session([&](const auto& path, auto stop) { return host.open(path == "two", stop); },
                         fake::factory(probe));
    session.open("one");
    CHECK(until([&] { return session.status().phase == Phase::paused; }));
    const auto initial = session.status();
    CHECK(initial.format.duration == 16s && initial.format.sample_rate == 8000 && initial.format.channels == 1);
    CHECK(initial.metrics.submitted && !initial.metrics.played && !probe.starts);
    CHECK(!initial.waveform.empty() && initial.waveform.front().high == 1);
    host.armed = true;
    CHECK(session.seek(6s) && host.entered.try_acquire_for(5s));
    const auto pending = session.status();
    CHECK(pending.phase == Phase::buffering && pending.position == 6s && !pending.metrics.submitted);
    CHECK(pending.generation > initial.generation && pending.source == initial.source);

    if (action == Interrupt::suspend || action == Interrupt::suspend_play ||
        action == Interrupt::suspend_revoke || action == Interrupt::suspend_revoke_offline) {
      CHECK(background(session, pending, host, probe, action));
    } else if (action == Interrupt::close) {
      session.close();
      CHECK(until([&] { return probe.released == 1; }));
      const auto closed = session.status();
      CHECK(closed.phase == Phase::closed && !closed.source && !closed.error && closed.waveform.empty());
    } else if (action == Interrupt::revoke) {
      CHECK(host.revoke.request_stop());
      CHECK(until([&] { return session.status().phase == Phase::failed; }));
      const auto failed = session.status();
      CHECK(failed.error == Error::cancelled && !failed.output_lost && !failed.metrics.submitted);
    } else if (action != Interrupt::destroy) {
      const bool replace = action == Interrupt::replace;
      if (replace) session.open("two");
      else CHECK(session.seek(12s));
      CHECK(until([&] { return session.status().phase == Phase::paused; }));
      const auto ready = session.status();
      CHECK(ready.generation > pending.generation && (ready.source != pending.source) == replace);
      CHECK(ready.position == (replace ? 0s : 12s) && !ready.error && !ready.wants_play);
      CHECK(ready.metrics.stale && ready.metrics.submitted && !ready.metrics.played && !probe.starts);
      CHECK(std::ranges::none_of(ready.waveform, [](Peak p) { return p.high == 7; }));
      CHECK(std::ranges::any_of(ready.waveform, [&](Peak p) { return p.high == (replace ? 25 : 13); }));
      CHECK(session.play());
      probe.consumed = 80;
      CHECK(until([&] { return session.status().metrics.played == 80; }));
      const auto playing = session.status();
      CHECK(playing.phase == Phase::playing && playing.position == ready.position + 10ms && probe.starts == 1);
    }
  }
  CHECK(!host.bad && host.interrupted == 1 && !probe.overlap && probe.devices == probe.released);
  return true;
}
} // namespace

int main() {
  if (!start_cost(false) || !start_cost(true)) return 1;
  if (!exercise(Interrupt::seek) || !exercise(Interrupt::replace) || !exercise(Interrupt::close) ||
      !exercise(Interrupt::revoke) || !exercise(Interrupt::destroy) || !exercise(Interrupt::suspend) ||
      !exercise(Interrupt::suspend_play)) return 1;
  const bool online = exercise(Interrupt::suspend_revoke);
  const bool offline = exercise(Interrupt::suspend_revoke_offline);
  if (!online || !offline) return 1;
  std::cout << "Range WAVE: seek, replace, close, revoke, destroy, suspend and reapprove OK (memory transport, fake output)\n";
}
