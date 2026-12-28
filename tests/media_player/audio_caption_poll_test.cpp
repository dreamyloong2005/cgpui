// Advance a real session's PCM cursor independently of TestApp's timer clock.
// No sound device, wall-clock playback or video refresh can expose the cue.
#include "../../examples/media/scene.hpp"
#include "cgpui/media/subtitles.hpp"
#include "cgpui/ui/observation/observer.hpp"
#include "cgpui/ui/test_app.hpp"

#include <algorithm>
#include <atomic>
#include <chrono>
#include <iostream>
#include <thread>

namespace {
using namespace cgpui::media;
using namespace std::chrono_literals;
using lab::media::Scene;

#define CHECK(...) do { if (!(__VA_ARGS__)) { std::cerr << __LINE__ << ": " #__VA_ARGS__ "\n"; return 1; } } while (false)

struct Clip final : Decoder {
  bool sent = false;
  Format format() const override { return {160ms, 8000, 1}; }
  Result<void> seek(Time, std::stop_token) override { sent = false; return {}; }
  Result<Sample> next(std::stop_token) override {
    if (sent) return End{};
    sent = true;
    return AudioBlock{0s, std::vector<std::int16_t>(1280)};
  }
};

struct Endpoint final : AudioOutput {
  explicit Endpoint(std::atomic<unsigned>& cursor) : cursor(cursor) {}
  std::atomic<unsigned>& cursor;
  OutputStatus buffers{};
  bool playing = false;
  Result<void> gain(float) override { return {}; }
  Result<void> reset() override { buffers = {}; playing = false; return {}; }
  Result<void> running(bool enable) override { playing = enable; return {}; }
  Result<void> submit(std::vector<std::int16_t> pcm) override {
    buffers.submitted += pcm.size();
    ++buffers.queued;
    return {};
  }
  Result<OutputStatus> status() override {
    if (playing) {
      buffers.played = cursor.load();
      buffers.queued = (buffers.submitted - buffers.played + 319) / 320;
    }
    return buffers;
  }
};
} // namespace

int main() {
  std::atomic<unsigned> cursor{};
  cgpui::TestApp app;
  cgpui::FrameObserver observer(app);
  auto w = app.open_window(cgpui::WindowOptions{}.size(640, 480), std::make_unique<Scene>(
      "audio", [](const auto&, auto) { return std::make_unique<Clip>(); },
      [&](Format) { return std::make_unique<Endpoint>(cursor); }));
  auto& scene = *w.root_view_as<Scene>();
  const auto wait = [&](Phase phase, std::chrono::milliseconds at) {
    cursor = static_cast<unsigned>(at.count() * 8);
    const auto end = std::chrono::steady_clock::now() + 5s;
    do {
      const auto p = scene.session.status();
      if (p.error) return false;
      // All PCM is prebuffered: only the position can change during playback.
      if (p.phase == phase && p.position == at && p.metrics.submitted == 1280) return true;
      std::this_thread::sleep_for(1ms);
    } while (std::chrono::steady_clock::now() < end);
    return false;
  };
  const auto caption = [&](std::string_view text) {
    const auto frame = observer.latest(w);
    if (!frame || scene.player.subtitle() != text) return false;
    const auto node = std::ranges::find(frame->nodes, "Subtitle", &cgpui::NodeSample::name);
    return text.empty() ? node == frame->nodes.end() : node != frame->nodes.end() && node->value == text;
  };
  const auto tick = [&](unsigned delay) {
    app.advance_time(delay - 1);
    if (!scene.ticking() || observer.take_async_invalidation()) return false;
    app.advance_time(1);
    const auto row = observer.take_async_invalidation();
    if (!row || row->window != w.runtime_id() || row->origin != cgpui::AsyncOrigin::timer ||
        row->invalidation != cgpui::DispatchInvalidation::render || row->dropped ||
        observer.take_async_invalidation() || scene.ticking()) return false;
    w.draw_frame();
    return scene.ticking();
  };

  CHECK(wait(Phase::paused, 0ms));
  auto track = Subtitles::parse_srt("1\n00:00:00,060 --> 00:00:00,082\nShort");
  CHECK(track && scene.player.set_subtitles(std::make_shared<Subtitles>(*track)));
  w.draw_frame();
  w.dispatch_keystroke({.key_code = 'C'}); // Start with subtitles hidden.
  CHECK(scene.session.play() && wait(Phase::playing, 0ms));
  w.draw_frame();
  observer.set_async_limit(8);
  CHECK(wait(Phase::playing, 50ms) && tick(50) && caption(""));

  // The next 50 ms timer would miss the entire cue. Replace it in place.
  w.dispatch_keystroke({.key_code = 'C'});
  w.draw_frame();
  CHECK(wait(Phase::playing, 66ms) && tick(16) && caption("Short"));
  app.advance_time(16);
  CHECK(scene.ticking() && !observer.take_async_invalidation() && caption("Short"));
  CHECK(wait(Phase::playing, 82ms) && tick(16) && caption(""));

  // Hiding captions must also retire the fast timer, not just coalesce
  // small changes in the playhead. Advance the PCM by a full 50 ms.
  w.dispatch_keystroke({.key_code = 'C'});
  w.draw_frame();
  CHECK(wait(Phase::playing, 132ms) && tick(50) && caption(""));
  app.advance_time(50);
  CHECK(scene.ticking() && !observer.take_async_invalidation() && !scene.player.uploads());
  return 0;
}
