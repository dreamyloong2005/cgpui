// Real player and session worker, simulated endpoint loss. No system device.
#include "still.hpp"
#include "cgpui/media/player.hpp"
#include "cgpui/ui/observation/observer.hpp"
#include "cgpui/ui/runtime_context.hpp"
#include "cgpui/ui/test_app.hpp"

#include <algorithm>
#include <atomic>
#include <iostream>
#include <thread>

#define CHECK(...) do { if (!(__VA_ARGS__)) { std::cerr << __LINE__ << ": " #__VA_ARGS__ "\n"; return 1; } } while (false)

namespace {
using namespace cgpui::media;
using namespace std::chrono_literals;

struct Clip final : Decoder {
  int packet = 0;
  Time pts{};
  Format format() const override { return {4s, 48000, 1, 1, 1}; }
  Result<void> seek(Time t, std::stop_token) override { packet = 0; pts = t; return {}; }
  Result<Sample> next(std::stop_token) override {
    if (packet++ == 0) return VideoFrame{pts, 4s - pts, {32, 64, 96, 255}};
    if (packet == 2) return AudioBlock{pts, std::vector<std::int16_t>(12000, 1024)};
    return End{};
  }
};

struct Endpoint final : AudioOutput {
  explicit Endpoint(std::atomic_bool& lose) : lose(lose) {}
  std::atomic_bool& lose;
  OutputStatus clock{};
  bool silent = false;
  Result<void> reset() override { clock = {}; silent = false; return {}; }
  Result<void> gain(float value) override { silent = value == 0; return {}; }
  Result<void> submit(std::vector<std::int16_t> pcm) override {
    if (!silent) return std::unexpected(Error::unsupported);
    clock.submitted += pcm.size();
    ++clock.queued;
    return {};
  }
  Result<void> running(bool enabled) override {
    if (enabled && lose.exchange(false)) return std::unexpected(Error::unavailable);
    return {};
  }
  Result<OutputStatus> status() override { return clock; }
};

struct Host final : cgpui::View {
  explicit Host(MediaSession& session) : player({321}, session, Player::AudioControls::disabled) {}
  Player player;
  cgpui::AnyElement render(cgpui::ViewContext& cx) override {
    (void)player.layout({{}, cx.viewport_size}, cx);
    cgpui::WidgetTreeBuilder tree(cx);
    player.append_elements(tree, tree.root(), true);
    tree.install(cx);
    return {};
  }
  void paint(cgpui::PaintList& list, cgpui::Size) override { player.paint(list, cgpui::workbench_theme({})); }
  cgpui::EventResult handle_event(const cgpui::PlatformEvent& e, const cgpui::ViewContext& cx) override {
    return player.handle_event(e, cx);
  }
};

bool wait(MediaSession& session, Phase phase) {
  const auto until = std::chrono::steady_clock::now() + 5s;
  while (session.status().phase != phase) {
    if (std::chrono::steady_clock::now() >= until) return false;
    std::this_thread::sleep_for(1ms);
  }
  return true;
}
} // namespace

int main() {
  using namespace cgpui;
  std::atomic_bool lose{};
  std::atomic_int opens{};
  MediaSession session([](const auto& path, auto) -> media::Result<std::unique_ptr<Decoder>> {
    if (path == "bad") return std::unexpected(media::Error::unavailable);
    if (path == "silent") return std::make_unique<lab::media::probe::Still>();
    return std::make_unique<Clip>();
  }, [&](Format) { ++opens; return std::make_unique<Endpoint>(lose); });
  session.set_muted(true);
  session.set_volume(0);
  session.open("clip");
  TestApp app;
  FrameObserver observer(app);
  auto w = app.open_window(WindowOptions{}.size(640, 480), std::make_unique<Host>(session));
  auto& player = w.root_view_as<Host>()->player;
  const auto& p = player.playback();
  const auto settle = [&](Phase phase) {
    if (!wait(session, phase)) return false;
    w.draw_frame();
    return p.phase == phase && p.muted && !p.volume;
  };
  const auto node = [&](std::string_view name) {
    const auto frame = observer.latest(w);
    for (const auto& item : frame->nodes) if (item.name == name) return item;
    return NodeSample{};
  };
  const auto key = [&](unsigned code, bool repeated = false) {
    w.dispatch_keystroke({.key_code = code, .repeated = repeated});
  };
  const auto retry = [&] {
    const auto id = node("Retry audio output").element_id;
    return id && w.dispatch_platform_event(AccessibilityActionRequested{
        .kind = AccessibilityActionKind::invoke, .element_id = id->value});
  };
  CHECK(settle(Phase::paused) && opens == 1 && node("Play").enabled && !node("Volume").enabled);
  const auto source = p.source;
  key('O', true);
  key('M');
  key(38);
  CHECK(session.status().generation == p.generation);
  key('O');
  CHECK(settle(Phase::paused) && !p.wants_play && opens == 2 && source == p.source);
  key(32);
  CHECK(settle(Phase::playing));
  key('O');
  CHECK(settle(Phase::playing) && p.wants_play && opens == 3 && source == p.source);
  key(32);
  player.set_immersive(true);
  CHECK(settle(Phase::paused) && node("Show controls").enabled);

  for (int action = 0; action < 5; ++action) {
    lose = true;
    key(32);
    CHECK(settle(Phase::failed) && p.output_lost && player.state_label() == "Audio output lost");
    const auto button = node("Retry audio output");
    CHECK(button.enabled && button.bounds && !node("Seek").enabled && !node("Play").element_id);
    PaintList list;
    player.paint(list, workbench_theme({}));
    CHECK(std::ranges::any_of(list.commands(), [](const auto& c) { return c.text.content == "Retry"; }));
    const auto generation = p.generation;
    key(32, true);
    key('O', true);
    CHECK(session.status().generation == generation);
    if (action == 0) CHECK(retry());
    if (action == 1) key(32);
    if (action == 2) key('O');
    if (action == 3) for (bool down : {true, false})
      w.dispatch_pointer_button(MouseButton::left, down, {button.bounds->origin.x + 8, button.bounds->origin.y + 8});
    if (action == 4) break; // Leave the failed generation's actions installed.
    CHECK(settle(Phase::paused) && p.generation > generation && p.source == source && !p.output_lost);
    CHECK(opens == 4 + action && !p.wants_play && !p.error && node("Show controls").enabled);
  }
  session.open("replacement");
  CHECK(wait(session, Phase::paused));
  (void)retry();
  key('O');
  CHECK(settle(Phase::paused) && p.source != source && opens == 8 && !p.wants_play);
  session.open("silent");
  CHECK(settle(Phase::paused));
  key('O');
  CHECK(session.status().generation == p.generation);
  session.open("bad");
  CHECK(settle(Phase::failed) && !p.output_lost && !node("Retry audio output").element_id);
  key(32);
  key('O');
  CHECK(session.status().generation == p.generation && opens == 8);
  return 0;
}
