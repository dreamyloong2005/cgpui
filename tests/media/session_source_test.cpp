#include "session_output_fixture.hpp"

namespace {
using namespace session_output_fixture;

struct Retirement {
  std::binary_semaphore entered{0}, release{0};
  std::atomic<bool> timed_out{};
};

// Fail the first read after the playing device consumes part of the
// prebuffer. Hold destruction between that error and its publication.
struct Original final : Decoder {
  explicit Original(Retirement& retired) : gate(retired) {}
  ~Original() override {
    if (!failed) return;
    gate.entered.release();
    if (!gate.release.try_acquire_for(5s)) gate.timed_out = true;
  }
  Format format() const override { return {1s, 8000, 1, 1, 1}; }
  Result<void> seek(Time target, std::stop_token) override {
    at = target;
    step = 0;
    return {};
  }
  Result<Sample> next(std::stop_token) override {
    if (step++ == 0) return Sample{VideoFrame{at, 1s - at, {90, 80, 70, 255}}};
    if (step == 2) return Sample{AudioBlock{at, std::vector<std::int16_t>(1600, 7)}};
    failed = true;
    return std::unexpected(Error::corrupt);
  }

  Retirement& gate;
  Time at{};
  int step = 0;
  bool failed = false;
};

bool until(auto ready) {
  const auto end = std::chrono::steady_clock::now() + 5s;
  do {
    if (ready()) return true;
    std::this_thread::sleep_for(1ms);
  } while (std::chrono::steady_clock::now() < end);
  return false;
}

enum class Command { none, seek, reopen };

bool exercise(Command command) {
  Probe p;
  Retirement gate;
  MediaSession session([&](const auto& path, auto) -> Result<std::unique_ptr<Decoder>> {
    if (++p.decoders == 1) return std::make_unique<Original>(gate);
    // The same alias now resolves to a different picture.
    return std::make_unique<Clip>(path);
  }, factory(p));
  CHECK(session.open_at("clip", 125ms));
  CHECK(until([&] { return session.status().phase == Phase::paused; }));
  const auto initial = session.status();
  CHECK(initial.position == 125ms && initial.frame && initial.frame->rgba.at(0) == 90);
  CHECK(initial.metrics.submitted == 1600 && !initial.metrics.played && session.play());
  p.consumed = 320;
  CHECK(gate.entered.try_acquire_for(5s));
  const auto old = session.status();
  bool accepted = true;
  if (command == Command::seek) accepted = session.seek(375ms);
  if (command == Command::reopen) accepted = session.reopen_output();
  const auto pending = session.status();
  gate.release.release();
  CHECK(accepted && old.phase == Phase::playing && old.source == initial.source);
  const auto target = command == Command::seek ? 375ms : 125ms;
  CHECK(pending.source == old.source && pending.position == target);
  if (command != Command::none)
    CHECK(pending.generation > old.generation && pending.phase == Phase::buffering && !pending.frame);

  CHECK(until([&] { return p.decoders > 1 || session.status().phase == Phase::failed; }));
  CHECK(command != Command::seek || p.decoders == 1);
  CHECK(command != Command::reopen || p.decoders == 1);
  const auto failed = session.status();
  CHECK(!gate.timed_out && failed.phase == Phase::failed && failed.position == target);
  CHECK(failed.generation == pending.generation && failed.source == old.source && !failed.frame);
  CHECK(failed.error == (command == Command::none ? Error::corrupt : Error::unavailable));
  CHECK(!failed.output_lost && !failed.wants_play && !failed.needs_poll() && !session.reopen_output());
  CHECK(p.decoders == 1 && p.attempts == 1 && p.released == 1 && p.starts == 1);

  CHECK(session.open_at("clip", target));
  CHECK(until([&] { return session.status().phase == Phase::paused; }));
  const auto fresh = session.status();
  CHECK(fresh.source != old.source && fresh.generation > failed.generation && !fresh.wants_play);
  CHECK(fresh.position == target && fresh.frame && fresh.frame->pts == target && fresh.frame->rgba.at(0) == 1);
  CHECK(!fresh.error && !fresh.output_lost && !fresh.metrics.stale && !fresh.metrics.played);
  CHECK(p.decoders == 2 && p.attempts == 2 && p.starts == 1 && !p.overlap);
  return true;
}
} // namespace

int main() {
  const bool control = exercise(Command::none);
  const bool seek = exercise(Command::seek);
  const bool reopen = exercise(Command::reopen);
  return control && seek && reopen ? 0 : 1;
}
