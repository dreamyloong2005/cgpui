// Real transport and widget; deterministic decoder and output, no device.
#include "../../examples/studio/playback.hpp"
#include "cgpui/ui/observation/observer.hpp"
#include "cgpui/ui/runtime_context.hpp"
#include "cgpui/ui/test_app.hpp"

#include <atomic>
#include <iostream>
#include <semaphore>
#include <thread>

#define CHECK(...) do { if (!(__VA_ARGS__)) { std::cerr << __LINE__ << ": " #__VA_ARGS__ "\n"; return 1; } } while (false)

namespace {
using namespace cgpui;
using namespace std::chrono_literals;
using lab::studio::Playback;
using media::Phase;

struct Clip final : media::Decoder {
  int packet = 0;
  media::Time pts{};
  media::Format format() const override { return {4s, 48000, 1, 2, 2}; }
  media::Result<void> seek(media::Time at, std::stop_token) override { packet = 0; pts = at; return {}; }
  media::Result<media::Sample> next(std::stop_token) override {
    if (packet++ == 0) return media::VideoFrame{pts, 4s - pts, std::vector<std::uint8_t>(16, 255)};
    if (packet == 2) return media::AudioBlock{pts, std::vector<std::int16_t>(12000, 4096)};
    return media::End{};
  }
};

struct RateGate {
  std::binary_semaphore entered{0}, resume{0};
};

struct Device final : media::AudioOutput {
  explicit Device(RateGate& gate) : gate(gate) {}
  RateGate& gate;
  media::OutputStatus clock{};
  bool silent = false;
  bool supports_rate() const override { return true; }
  media::Result<void> rate(float value) override {
    if (!silent) return std::unexpected(media::Error::unsupported);
    if (value == 1.25F) {
      gate.entered.release();
      if (!gate.resume.try_acquire_for(5s)) return std::unexpected(media::Error::decode);
    }
    return {};
  }
  media::Result<void> reset() override { clock = {}; silent = false; return {}; }
  media::Result<void> gain(float value) override {
    if (value != 0) return std::unexpected(media::Error::unsupported);
    silent = true;
    return {};
  }
  media::Result<void> submit(std::vector<std::int16_t> pcm) override {
    if (!silent) return std::unexpected(media::Error::unsupported);
    clock.submitted += pcm.size();
    ++clock.queued;
    return {};
  }
  media::Result<void> running(bool run) override {
    if (run && !silent) return std::unexpected(media::Error::unsupported);
    if (run && !clock.played) { clock.played = 1920; --clock.queued; }
    return {};
  }
  media::Result<media::OutputStatus> status() override { return clock; }
};

struct Pane final : View {
  explicit Pane(Playback& owner) : video(owner) {}
  Playback& video;
  bool shown = true, ready = false;
  AnyElement render(ViewContext& cx) override {
    WidgetTreeBuilder builder(cx);
    ready = shown && video.append({{}, cx.viewport_size}, builder, cx, true);
    if (!shown) video.hide(cx);
    builder.install(cx);
    return {};
  }
  void paint(PaintList& list, Size size) override {
    if (shown) video.paint(list, {{}, size}, workbench_theme({}));
  }
  EventResult handle_event(const PlatformEvent& event, const ViewContext& cx) override {
    return video.event(event, cx);
  }
};
} // namespace

int main() {
  std::atomic<int> opens{};
  RateGate rate;
  Playback video("fixture", [&](const std::filesystem::path&, std::stop_token) {
    ++opens;
    return std::make_unique<Clip>();
  }, [&](media::Format) { return std::make_unique<Device>(rate); });
  Playback empty("");
  TestApp app;
  FrameObserver observer(app);
  const auto open = [&](Playback& owner) {
    return app.open_window(WindowOptions{}.size(680, 420), std::make_unique<Pane>(owner));
  };
  auto w = open(video);
  auto& pane = *w.root_view_as<Pane>();
  const auto settle = [&](const TestAppWindow& window, Phase phase) {
    const auto end = std::chrono::steady_clock::now() + 5s;
    do {
      window.draw_frame();
      const auto p = video.status();
      if (p.error) return false;
      if (p.phase == phase && !p.rate_pending && (phase != Phase::playing || p.metrics.played)) {
        window.draw_frame();
        return true;
      }
      std::this_thread::sleep_for(1ms);
    } while (std::chrono::steady_clock::now() < end);
    return false;
  };
  const auto node = [&](std::string_view name) {
    if (auto f = observer.latest(w)) for (const auto& n : f->nodes) if (n.name == name) return n;
    return NodeSample{};
  };
  const auto press = [&](NodeSample control) {
    const auto [p, s] = *control.bounds;
    w.dispatch_pointer_button(MouseButton::left, true, {p.x + s.width / 2, p.y + s.height / 2});
  };

  pane.shown = false;
  w.draw_frame();
  CHECK(!opens && !video.ticking() && video.status().phase == Phase::closed);
  pane.shown = true;
  CHECK(settle(w, Phase::paused) && pane.ready && opens == 1 && video.uploads() == 1 && !video.ticking());
  const auto muted = node("Muted"), volume = node("Volume");
  CHECK(muted.element_id && muted.bounds && !muted.enabled && volume.element_id && volume.bounds && !volume.enabled);
  w.dispatch_keystroke({.key_code = 'M'});
  w.dispatch_keystroke({.key_code = 38});
  press(muted);
  w.dispatch_pointer_button(MouseButton::left, false, muted.bounds->origin);
  press(volume);
  CHECK(!w.input_state().pointer_captured);
  w.dispatch_pointer_button(MouseButton::left, false, volume.bounds->origin);
  (void)w.dispatch_platform_event(AccessibilityActionRequested{.kind = AccessibilityActionKind::invoke,
      .element_id = muted.element_id->value});
  (void)w.dispatch_platform_event(AccessibilityActionRequested{.kind = AccessibilityActionKind::set_range_value,
      .element_id = volume.element_id->value, .numeric_value = 85});
  CHECK(video.status().muted && video.status().volume == 0);

  CHECK(node("Playback speed").enabled);
  w.dispatch_keystroke({.key_code = 'R'});
  CHECK(rate.entered.try_acquire_for(5s));
  w.draw_frame();
  const bool pending = video.status().rate_pending && video.ticking() && video.status().phase == Phase::paused;
  rate.resume.release();
  CHECK(pending && settle(w, Phase::paused) && !video.ticking() && video.status().muted);
  CHECK(node("Playback speed").value == "1.25x" && video.uploads() == 1);
  w.draw_frame();
  w.dispatch_keystroke({.key_code = 32});
  CHECK(settle(w, Phase::playing) && video.ticking() && video.status().position == 40ms);
  app.advance_time(16);
  // The fake endpoint is stationary. Rearm without consuming a render;
  // a hidden pane must still cancel this replacement timer below.
  CHECK(video.ticking() && video.status().position == 40ms);
  w.draw_frame();
  CHECK(video.ticking() && node("Seek").bounds);
  press(node("Seek"));
  CHECK(w.input_state().pointer_captured);
  const auto generation = video.status().generation;
  pane.shown = false;
  CHECK(settle(w, Phase::paused) && !w.input_state().pointer_captured && !video.ticking());
  CHECK(!video.status().wants_play && video.status().generation == generation && video.status().position == 40ms);
  app.advance_time(100);
  pane.shown = true;
  CHECK(settle(w, Phase::playing) && video.ticking() && video.uploads() == 1);
  w.dispatch_keystroke({.key_code = 32});
  CHECK(settle(w, Phase::paused) && !video.ticking());

  // Transfer without redrawing the old tree. Its Play action must not
  // reach the new window, nor should a late hide disturb its transport.
  const auto play = node("Play").element_id;
  CHECK(play);
  pane.shown = false;
  auto child = open(video);
  CHECK(settle(child, Phase::paused) && opens == 1 && video.uploads() == 2 && !video.ticking());
  (void)w.dispatch_platform_event(AccessibilityActionRequested{.kind = AccessibilityActionKind::invoke,
      .element_id = play->value});
  CHECK(!video.status().wants_play && video.status().generation == generation);
  child.dispatch_keystroke({.key_code = 32});
  CHECK(settle(child, Phase::playing));
  w.draw_frame();
  CHECK(video.status().wants_play && video.ticking());
  child.simulate_resize({300, 200}, {1});
  CHECK(settle(child, Phase::paused) && !video.ticking());
  child.simulate_resize({680, 420}, {1});
  CHECK(settle(child, Phase::playing) && opens == 1 && video.ticking());
  CHECK(video.status().rate == 1.25F && video.status().muted && video.status().volume == 0);

  auto blank = open(empty);
  blank.draw_frame();
  CHECK(!blank.root_view_as<Pane>()->ready && empty.status().phase == Phase::closed && !empty.ticking());
  return 0;
}
