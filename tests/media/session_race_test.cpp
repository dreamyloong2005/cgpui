#include "cgpui/media/session.hpp"

#include <atomic>
#include <chrono>
#include <iostream>
#include <semaphore>
#include <thread>
#include <utility>

#define CHECK(...) do { if (!(__VA_ARGS__)) { std::cerr << __LINE__ << ": " #__VA_ARGS__ "\n"; return false; } } while (false)

namespace {
using namespace cgpui::media;
using namespace std::chrono_literals;

bool until(auto predicate) {
  const auto end = std::chrono::steady_clock::now() + 5s;
  do {
    if (predicate()) return true;
    std::this_thread::sleep_for(1ms);
  } while (std::chrono::steady_clock::now() < end);
  return false;
}

struct Gate {
  std::binary_semaphore entered{0}, release{0};
  std::stop_token token;

  bool block(std::stop_token stop, bool cooperative = false) {
    token = stop;
    std::stop_callback wake(stop, [this, cooperative] {
      if (cooperative) release.release();
    });
    entered.release();
    return release.try_acquire_for(5s);
  }
};

struct Probe {
  const std::thread::id owner = std::this_thread::get_id();
  std::atomic<int> opened{0}, destroyed{0}, seeks{0};
  std::atomic<bool> bad{false};
  Gate old_open, first_sample, landing;

  Result<std::unique_ptr<AudioOutput>> audio(Format) {
    bad = true; // Video-only streams must never touch a device.
    return std::unexpected(Error::unavailable);
  }
};

class Fake final : public Decoder {
 public:
  Fake(Probe& probe, std::filesystem::path path) : p(probe), file(std::move(path)) {
    if (worker == p.owner) p.bad = true;
    ++p.opened;
  }
  ~Fake() override { check(); ++p.destroyed; }

  Format format() const override {
    check();
    return Format{.duration = file == "old" ? 7s : 2s, .width = 2, .height = 2};
  }

  Result<void> seek(Time at, std::stop_token stop) override {
    check();
    if (file != "latest" || at != 750ms || stop.stop_requested()) p.bad = true;
    ++p.seeks;
    pts = at;
    sent = false;
    return {};
  }

  Result<Sample> next(std::stop_token stop) override {
    check();
    if (std::exchange(sent, true)) return Sample{End{}};
    if (file == "old") return Sample{VideoFrame{0s, 7s, std::vector<std::uint8_t>(16, 1)}};
    if (pts == 0s) {
      if (!p.first_sample.block(stop, file == "close")) p.bad = true;
      // Deliberately return pixels even after cancellation. The old frame
      // spans the seek target, so PTS filtering alone cannot reject it.
      return Sample{VideoFrame{0s, 2s, std::vector<std::uint8_t>(16, 2)}};
    }
    if (!p.landing.block(stop)) p.bad = true;
    return Sample{VideoFrame{pts, 2s - pts, std::vector<std::uint8_t>(16, 3)}};
  }

 private:
  void check() const { if (std::this_thread::get_id() != worker) p.bad = true; }
  Probe& p;
  const std::filesystem::path file;
  const std::thread::id worker = std::this_thread::get_id();
  Time pts{};
  bool sent = false;
};

OpenDecoder open(Probe& p) {
  return [&p](const std::filesystem::path& path, std::stop_token stop) -> Result<std::unique_ptr<Decoder>> {
    if (std::this_thread::get_id() == p.owner) p.bad = true;
    if (path == "old" && !p.old_open.block(stop)) p.bad = true;
    return std::make_unique<Fake>(p, path);
  };
}

bool replace_and_seek() {
  Probe p;
  {
    MediaSession session(open(p), [&](Format f) { return p.audio(f); });
    session.open("old");
    CHECK(p.old_open.entered.try_acquire_for(5s));
    const auto old = session.status();
    CHECK(old.phase == Phase::opening && !old.frame && !session.seek(750ms));
    session.open("latest");
    const auto latest = session.status();
    CHECK(latest.generation > old.generation && !latest.frame && !latest.format.width);
    CHECK(p.old_open.token.stop_requested());
    p.old_open.release.release();
    CHECK(p.first_sample.entered.try_acquire_for(5s));
    const auto ready = session.status();
    CHECK(ready.phase == Phase::buffering && ready.format.width == 2 && !ready.wants_play);
    CHECK(ready.generation == latest.generation && ready.format.duration == 2s && !ready.frame);
    CHECK(session.seek(750ms));
    const auto seeking = session.status();
    CHECK(seeking.phase == Phase::buffering && seeking.position == 750ms);
    CHECK(seeking.generation > latest.generation && !seeking.frame && p.first_sample.token.stop_requested());
    p.first_sample.release.release();
    CHECK(p.landing.entered.try_acquire_for(5s));
    CHECK(!session.status().frame && !p.landing.token.stop_requested());
    p.landing.release.release();
    CHECK(until([&] { auto s = session.status(); return s.phase == Phase::paused && s.frame; }));
    auto current = session.status();
    CHECK(current.generation == seeking.generation && current.frame && current.frame->pts == 750ms);
    CHECK(current.frame->rgba == std::vector<std::uint8_t>(16, 3) && !current.error && !current.wants_play);
  }
  CHECK(!p.bad && p.opened == 2 && p.destroyed == 2 && p.seeks == 1);
  return true;
}

bool blocked_shutdown(bool explicit_close) {
  Probe p;
  {
    MediaSession session(open(p), [&](Format f) { return p.audio(f); });
    session.open("close");
    CHECK(p.first_sample.entered.try_acquire_for(5s));
    if (explicit_close) {
      session.close();
      CHECK(session.status().phase == Phase::closed && !session.status().frame);
      CHECK(until([&] { return p.destroyed == 1; }));
      CHECK(session.status().phase == Phase::closed && !session.status().frame);
    }
  }
  CHECK(!p.bad && p.first_sample.token.stop_requested() && p.opened == 1 && p.destroyed == 1);
  return true;
}
} // namespace

int main() {
  return replace_and_seek() && blocked_shutdown(true) && blocked_shutdown(false) ? 0 : 1;
}
