#include "../../examples/media/scene.hpp"
#include "../../examples/media/subtitle_file.hpp"
#include "still.hpp"
#include "cgpui/ui/observation/observer.hpp"
#include "cgpui/ui/test_app.hpp"

#include <algorithm>
#include <iostream>
#include <thread>

#define CHECK(...) do { if (!(__VA_ARGS__)) { std::cerr << __LINE__ << ": " #__VA_ARGS__ "\n"; return 1; } } while (false)

int main() {
  using namespace cgpui;
  using namespace cgpui::media;
  using namespace std::chrono_literals;
  using lab::media::Scene;
  TestApp app;
  FrameObserver observer(app);
  auto w = app.open_window(WindowOptions{}.size(900, 660), std::make_unique<Scene>("still",
      [](const auto&, auto) { return std::make_unique<lab::media::probe::Still>(); }, OpenOutput{}));
  auto& scene = *w.root_view_as<Scene>();
  auto& player = scene.player;
  const auto& p = player.playback();
  const auto settle = [&] {
    const auto end = std::chrono::steady_clock::now() + 5s;
    do {
      w.draw_frame();
      if (p.phase == Phase::paused) return true;
      std::this_thread::sleep_for(1ms);
    } while (!p.error && std::chrono::steady_clock::now() < end);
    return false;
  };
  const auto node = [&](std::string_view name) {
    const auto frame = observer.latest(w);
    for (const auto& item : frame->nodes) if (item.name == name) return item;
    return NodeSample{};
  };
  const auto key = [&](unsigned code, bool repeat = false) {
    w.dispatch_keystroke({.key_code = code, .repeated = repeat});
    w.draw_frame();
  };
  const auto invoke = [&](std::string_view name) {
    const auto id = node(name).element_id;
    return id && w.dispatch_platform_event(AccessibilityActionRequested{
        .kind = AccessibilityActionKind::invoke, .element_id = id->value});
  };
  const auto click = [&](Rect box) {
    const Point point{box.origin.x + 5, box.origin.y + 5};
    for (bool press : {true, false}) w.dispatch_pointer_button(MouseButton::left, press, point);
    w.draw_frame();
  };
  auto sample = lab::media::load_srt(std::filesystem::path(CGPUI_SOURCE_ROOT) / "examples/media/sync.srt");
  CHECK(sample && sample->size() == 3);
  CHECK(!lab::media::load_srt({}) && !lab::media::load_srt(CGPUI_SOURCE_ROOT));
  auto track = std::make_shared<Subtitles>(std::move(*sample));
  CHECK(player.set_subtitles(track) && settle());
  const auto source = p.source;
  CHECK(p.rate_supported && player.subtitle() == "First pulse\nLeft and right");
  CHECK(node("Subtitle").role == AccessibilityRole::text && node("Subtitle").value == player.subtitle());
  const auto uploads = player.uploads();
  key('R');
  CHECK(p.rate == 1.25F && node("Playback speed").value == "1.25x");
  key('R', true);
  CHECK(p.rate == 1.25F && invoke("Playback speed"));
  w.draw_frame();
  CHECK(p.rate == 1.5F && node("Playback speed").bounds);
  click(*node("Playback speed").bounds);
  CHECK(p.rate == 2 && p.position == 0s);
  for (float expected : {0.5F, 0.75F, 1.0F}) { key('R'); CHECK(p.rate == expected); }
  key('C', true);
  CHECK(!player.subtitle().empty() && invoke("Hide subtitles"));
  w.draw_frame();
  CHECK(player.subtitle().empty() && !node("Subtitle").element_id && node("Show subtitles").bounds);
  click(*node("Show subtitles").bounds);
  CHECK(!player.subtitle().empty() && player.uploads() == uploads);
  const auto bar = player.seek_bounds();
  w.dispatch_pointer_button(MouseButton::left, true,
      {bar.origin.x + bar.size.width / 2, bar.origin.y + 10});
  key('R');
  CHECK(player.preview() == 3s && player.subtitle().starts_with("First") && p.rate == 1);
  key(27);
  key(39);
  CHECK(settle() && p.source == source && player.subtitle() == "Second pulse");
  key(39);
  CHECK(settle() && player.subtitle().empty() && !node("Subtitle").element_id);
  key(39);
  CHECK(settle() && player.subtitle() == "第四秒\nFourth second");
  w.simulate_resize({470, 348}, {1});
  w.draw_frame();
  CHECK(scene.ready && node("Playback speed").bounds && node("Hide subtitles").bounds);
  const auto speed = *node("Playback speed").bounds, cc = *node("Hide subtitles").bounds;
  CHECK(cc.origin.x + cc.size.width < speed.origin.x && speed.origin.y + speed.size.height < player.volume_bounds().origin.y);
  const auto wide = Subtitles::parse_srt("1\n00:00:00,000 --> 00:00:06,000\n" + std::string(170, 'W'));
  CHECK(wide && player.set_subtitles(std::make_shared<Subtitles>(*wide)));
  w.draw_frame();
  PaintList list;
  player.paint(list, workbench_theme({}));
  CHECK(node("Subtitle").value.size() == 170);
  CHECK(std::ranges::any_of(list.commands(), [](const auto& c) {
    return c.kind == PaintCommandKind::text && c.text.content.starts_with("W") &&
           c.text.content.ends_with("…") && c.text.lines.size() == 1 && c.clip_rect;
  }));
  CHECK(player.set_subtitles(nullptr) && player.subtitle().empty() && player.set_subtitles(track));
  scene.session.open("still");
  key('R'); // action from the old layout must not change the new source
  CHECK(settle() && p.source != source && p.rate == 1 && player.subtitle().empty());
  CHECK(!node("Hide subtitles").element_id && !node("Show subtitles").element_id);
  scene.session.close();
  CHECK(!player.set_subtitles(track));
  return 0;
}
