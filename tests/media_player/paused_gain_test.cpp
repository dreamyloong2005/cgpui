// Freeze the worker in gain() until after the paused view has rendered.
// A single optimistic redraw must not hide a later endpoint failure.
#include "../../examples/media/scene.hpp"
#include "cgpui/ui/observation/observer.hpp"
#include "cgpui/ui/test_app.hpp"

#include <algorithm>
#include <atomic>
#include <chrono>
#include <iostream>
#include <semaphore>
#include <thread>

namespace {
using namespace cgpui::media;
using namespace std::chrono_literals;
using lab::media::Scene;

#define CHECK(...) do { if (!(__VA_ARGS__)) { std::cerr << __LINE__ << ": " #__VA_ARGS__ "\n"; return false; } } while (false)

struct Clip final : Decoder {
  bool sent = false;
  Format format() const override { return {40ms, 8000, 1}; }
  Result<void> seek(Time, std::stop_token) override { sent = false; return {}; }
  Result<Sample> next(std::stop_token) override {
    if (sent) return End{};
    sent = true;
    return AudioBlock{0s, std::vector<std::int16_t>(320)};
  }
};

struct Gate {
  std::binary_semaphore entered{0}, resume{0};
  std::atomic<bool> armed{}, start{};
  std::atomic<float> gain{-1};
  bool fail;

  Result<void> wait() {
    entered.release();
    if (!resume.try_acquire_for(5s)) return std::unexpected(Error::decode);
    if (fail) return std::unexpected(Error::unavailable);
    return {};
  }
};

struct Endpoint final : AudioOutput {
  Gate& gate;
  OutputStatus buffers{};
  explicit Endpoint(Gate& g) : gate(g) {}
  Result<void> gain(float value) override {
    if (gate.armed.exchange(false)) {
      if (auto result = gate.wait(); !result) return result;
    }
    gate.gain = value;
    return {};
  }
  Result<void> reset() override { buffers = {}; return {}; }
  Result<void> submit(std::vector<std::int16_t> pcm) override {
    buffers = {0, pcm.size(), 1};
    return {};
  }
  Result<void> running(bool enabled) override {
    if (!enabled) return {};
    if (gate.start.exchange(false)) return gate.wait();
    return std::unexpected(Error::decode);
  }
  Result<OutputStatus> status() override { return buffers; }
};

bool exercise(bool mute, bool fail, bool reverse = false) {
  Gate gate{.fail = fail};
  cgpui::TestApp app;
  cgpui::FrameObserver observer(app);
  auto w = app.open_window(cgpui::WindowOptions{}.size(640, 480), std::make_unique<Scene>(
      "paused", [](const auto&, auto) { return std::make_unique<Clip>(); },
      [&](Format) { return std::make_unique<Endpoint>(gate); }));
  auto& scene = *w.root_view_as<Scene>();
  const auto settle = [&](Phase phase) {
    const auto end = std::chrono::steady_clock::now() + 5s;
    do {
      w.draw_frame();
      const auto& p = scene.player.playback();
      if (p.phase == phase && !scene.ticking()) return true;
      if (p.error) return false;
      std::this_thread::sleep_for(1ms);
    } while (std::chrono::steady_clock::now() < end);
    return false;
  };
  CHECK(settle(Phase::paused) && gate.gain == 0.15F);
  gate.armed = !reverse;
  gate.start = reverse;
  w.dispatch_keystroke({.key_code = reverse ? 32u : mute ? unsigned('M') : 38u});
  CHECK(gate.entered.try_acquire_for(5s));
  // Reverse a play request after Start has begun, before the worker
  // acknowledges it. The visible phase never leaves paused.
  if (reverse) w.dispatch_keystroke({.key_code = 32});
  w.draw_frame();
  const auto pending = scene.player.playback();
  observer.set_async_limit(8);
  // Recheck the worker without requesting another copy of the same
  // frame. The one-shot must rearm until the worker actually responds.
  app.advance_time(16);
  const bool polling = scene.ticking();
  gate.resume.release();
  CHECK(!observer.take_async_invalidation());
  CHECK(polling && !pending.rate_pending && pending.phase == Phase::paused);
  CHECK(pending.play_pending == reverse);
  CHECK(!pending.wants_play && pending.gain_pending == !reverse && pending.muted == mute && !pending.error);
  const auto until = std::chrono::steady_clock::now() + 5s;
  while (scene.session.status().needs_poll()) {
    CHECK(std::chrono::steady_clock::now() < until);
    std::this_thread::sleep_for(1ms);
  }
  app.advance_time(16);
  const auto request = observer.take_async_invalidation();
  CHECK(!scene.ticking() && request && request->origin == cgpui::AsyncOrigin::timer);
  CHECK(request->window == w.runtime_id() && request->invalidation == cgpui::DispatchInvalidation::render);
  CHECK(!observer.take_async_invalidation());
  CHECK(settle(fail ? Phase::failed : Phase::paused));
  const auto& p = scene.player.playback();
  CHECK(!p.needs_poll() && !p.metrics.played && p.output_lost == fail && p.source == pending.source);
  if (fail) {
    const auto frame = observer.latest(w);
    CHECK(frame && std::ranges::find(frame->nodes, "Retry audio output", &cgpui::NodeSample::name) != frame->nodes.end());
    w.dispatch_keystroke({.key_code = 32});
    CHECK(settle(Phase::paused) && p.generation == pending.generation + 1 && !p.wants_play);
  }
  CHECK(!p.error && p.muted == mute && gate.gain == (reverse ? 0.15F : mute ? 0 : 0.20F));
  return true;
}
} // namespace

int main() {
  if (!exercise(false, true, true) || !exercise(false, false, true)) return 1;
  return exercise(true, true) && exercise(false, true) && exercise(true, false) && exercise(false, false) ? 0 : 1;
}
