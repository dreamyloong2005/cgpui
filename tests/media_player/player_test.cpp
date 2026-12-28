// T1: real widget and worker, deterministic fake decoder and output clock.
#include "../../examples/media/scene.hpp"
#include "cgpui/ui/observation/observer.hpp"
#include "cgpui/ui/test_app.hpp"

#include <algorithm>
#include <cmath>
#include <iostream>
#include <thread>
#include <utility>

#define CHECK(...) do { if (!(__VA_ARGS__)) { std::cerr << __LINE__ << ": " #__VA_ARGS__ "\n"; return 1; } } while (false)

namespace {
using namespace cgpui::media;
using namespace std::chrono_literals;

struct Clip final : Decoder {
  explicit Clip(bool video) : video(video) {}
  bool video;
  Time pts{};
  int packet = 0;
  Format format() const override { return {4s, 48000, 2, video ? 16U : 0U, video ? 9U : 0U}; }
  Result<void> seek(Time at, std::stop_token) override { pts = at; packet = 0; return {}; }
  Result<Sample> next(std::stop_token) override {
    if (pts == 4s) return Sample{End{}};
    if (packet++ == 0 && video) return Sample{VideoFrame{pts, 4s - pts, std::vector<std::uint8_t>(576, 255)}};
    if (packet == (video ? 2 : 1)) {
      std::vector<std::int16_t> data(24000, 12000);
      data.front() = -12000;
      return Sample{AudioBlock{pts, std::move(data)}};
    }
    return Sample{End{}};
  }
};

struct Clock final : AudioOutput {
  OutputStatus value{};
  Result<void> reset() override { value = {}; return {}; }
  Result<void> submit(std::vector<std::int16_t> pcm) override {
    value.submitted += pcm.size() / 2;
    ++value.queued;
    return {};
  }
  Result<void> running(bool run) override {
    if (run && !value.played && value.queued) { value.played = 1920; --value.queued; }
    return {};
  }
  Result<void> gain(float) override { return {}; }
  Result<OutputStatus> status() override { return value; }
};
} // namespace

int main() {
  using namespace cgpui;
  using lab::media::Scene;
  TestApp app;
  FrameObserver observer(app);
  auto w = app.open_window(WindowOptions{}.size(900, 660), std::make_unique<Scene>("sample",
      [](const std::filesystem::path& file, std::stop_token) { return std::make_unique<Clip>(file != "audio"); },
      [](Format) { return std::make_unique<Clock>(); }));
  auto& scene = *w.root_view_as<Scene>();
  auto& player = scene.player;
  const auto& p = player.playback();
  const auto settle = [&](Phase phase) {
    const auto end = std::chrono::steady_clock::now() + 5s;
    do {
      w.draw_frame();
      if (p.phase == phase && (phase != Phase::playing || p.metrics.played)) return true;
      std::this_thread::sleep_for(1ms);
    } while (!p.error && std::chrono::steady_clock::now() < end);
    return false;
  };
  const auto key = [&](unsigned code) { w.dispatch_keystroke({.key_code = code}); w.draw_frame(); };
  const auto node = [&](std::string_view name) {
    auto frame = observer.latest(w);
    for (const auto& item : frame->nodes) if (item.name == name) return item;
    return NodeSample{};
  };
  const auto action = [&](std::string_view name, AccessibilityActionKind kind, double value = 0) {
    const auto id = node(name).element_id;
    return id && w.dispatch_platform_event(AccessibilityActionRequested{
        .kind = kind, .element_id = id->value, .numeric_value = value});
  };
  const auto at = [](Rect rect, float ratio) {
    return Point{rect.origin.x + rect.size.width * ratio, rect.origin.y + rect.size.height / 2};
  };
  CHECK(settle(Phase::paused) && scene.ready && p.volume == 0.15F && !p.muted && !p.wants_play);
  CHECK(p.frame && p.frame->pts == 0s && player.uploads() == 1 && !p.waveform.empty());
  CHECK(p.waveform.front() == Peak{-12000, 12000});
  CHECK(node("Media player").focusable && node("Seek").role == AccessibilityRole::slider);
  CHECK(node("Playback speed").element_id && !node("Playback speed").enabled);
  key('R');
  CHECK(p.rate == 1 && !p.error && !node("Hide subtitles").element_id);
  const auto video = player.video_bounds();
  CHECK(video.size.height > 0 && std::abs(video.size.width * 9 - video.size.height * 16) < 0.01F);
  CHECK(!contains(video, player.seek_bounds().origin));
  {
    PaintList list;
    player.paint(list, workbench_theme({}));
    CHECK(list.image_uploads().empty() && list.image_invalidations().empty());
    CHECK(std::ranges::count(list.commands(), PaintCommandKind::image, &PaintCommand::kind) == 1);
  }
  player.request_upload();
  w.draw_frame();
  CHECK(player.uploads() == 2);
  CHECK(action("Play", AccessibilityActionKind::invoke) && settle(Phase::playing));
  CHECK(p.wants_play && p.position == 40ms && node("Pause").element_id);
  key(32);
  CHECK(settle(Phase::paused) && !p.wants_play && p.position == 40ms && player.uploads() == 2);
  const auto seek = player.seek_bounds();
  const auto generation = p.generation;
  w.dispatch_pointer_button(MouseButton::left, true, at(seek, 0.25F));
  w.dispatch_pointer_move(at(seek, 0.75F));
  w.draw_frame();
  CHECK(w.input_state().pointer_captured && player.preview() == 3s && p.generation == generation);
  key(27);
  CHECK(!w.input_state().pointer_captured && !player.preview() && p.generation == generation && p.position == 40ms);
  w.dispatch_pointer_button(MouseButton::left, true, at(seek, 0.25F));
  w.dispatch_pointer_button(MouseButton::left, false, at(seek, 0.5F));
  CHECK(settle(Phase::paused) && p.position == 2s && p.frame && p.frame->pts == 2s);
  CHECK(!player.preview() && p.generation == generation + 1 && player.uploads() == 3);
  key(39);
  CHECK(settle(Phase::paused) && p.position == 3s);
  key(36);
  CHECK(settle(Phase::paused) && p.position == 0s);
  CHECK(action("Seek", AccessibilityActionKind::set_range_value, 1.5) && settle(Phase::paused) && p.position == 1500ms);
  const auto volume = player.volume_bounds();
  w.dispatch_pointer_button(MouseButton::left, true, at(volume, 0.5F));
  w.draw_frame();
  CHECK(p.volume == 0.5F && !player.preview());
  key(27);
  CHECK(p.volume == 0.15F && !w.input_state().pointer_captured);
  CHECK(action("Volume", AccessibilityActionKind::set_range_value, 75));
  key('M');
  CHECK(p.muted && p.volume == 0.75F && action("Unmute", AccessibilityActionKind::invoke));
  key(38);
  CHECK(!p.muted && std::abs(p.volume - 0.8F) < 1e-5F);
  CHECK(action("Volume", AccessibilityActionKind::set_range_value, -1));
  w.draw_frame();
  CHECK(std::abs(p.volume - 0.8F) < 1e-5F);
  const auto uploads = player.uploads();
  w.simulate_resize({1120, 800}, {2});
  w.draw_frame();
  CHECK(scene.ready && player.uploads() == uploads && player.seek_bounds().size.width < seek.size.width);
  w.simulate_resize({320, 200}, {1});
  w.draw_frame();
  CHECK(!scene.ready && !player.video_bounds().size.width && !node("Media player").element_id);
  w.simulate_resize({900, 660}, {1});
  w.draw_frame();
  w.dispatch_pointer_button(MouseButton::left, true, at(volume, 0.5F));
  w.dispatch_pointer_move(at(volume, 2));
  CHECK(scene.session.status().volume == 1 && w.input_state().pointer_captured);
  scene.session.open("audio");
  scene.session.set_volume(0.25F);
  CHECK(settle(Phase::paused) && scene.ready && !p.frame && !player.video_bounds().size.width);
  CHECK(!w.input_state().pointer_captured && p.volume == 0.25F);
  CHECK(!p.waveform.empty() && p.waveform.front().high && player.uploads() == uploads);
  scene.session.open("audio");
  w.dispatch_keystroke({.key_code = 38}); // old layout cannot adjust the new source
  CHECK(scene.session.status().volume == 0.25F);
  scene.session.close();
  key(32);
  CHECK(p.phase == Phase::closed && !p.wants_play && !node("Play").enabled);
  Player invalid({0}, scene.session);
  CHECK(!invalid.layout({{}, {900, 600}}) && !player.layout({{}, {429, 240}}));
  return 0;
}
