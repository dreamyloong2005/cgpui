#include "still.hpp"
#include "cgpui/media/player.hpp"
#include "cgpui/media/subtitles.hpp"
#include "cgpui/ui/observation/observer.hpp"
#include "cgpui/ui/runtime_context.hpp"
#include "cgpui/ui/test_app.hpp"

#include <iostream>
#include <thread>

#define CHECK(...) do { if (!(__VA_ARGS__)) { std::cerr << __LINE__ << ": " #__VA_ARGS__ "\n"; return 1; } } while (false)

namespace {
using namespace cgpui;

struct Host final : View {
  media::MediaSession session{[](const auto&, auto) { return std::make_unique<lab::media::probe::Still>(); }, {}};
  media::Player player{{123}, session};
  bool first = true;

  AnyElement render(ViewContext& cx) override {
    (void)player.layout({{}, cx.viewport_size}, cx);
    WidgetTreeBuilder tree(cx);
    player.append_elements(tree, tree.root(), first);
    tree.install(cx);
    first = false;
    return {};
  }
  void paint(PaintList& list, Size) override { player.paint(list, workbench_theme({})); }
  EventResult handle_event(const PlatformEvent& event, const ViewContext& cx) override {
    return player.handle_event(event, cx);
  }
};
} // namespace

int main() {
  using namespace std::chrono_literals;
  TestApp app;
  FrameObserver observer(app);
  auto w = app.open_window(WindowOptions{}.size(900, 600), std::make_unique<Host>());
  auto& host = *w.root_view_as<Host>();
  auto& player = host.player;
  host.session.open("still");
  auto track = media::Subtitles::parse_srt("1\n00:00:00,000 --> 00:00:05,000\nOverlay");
  CHECK(track && player.set_subtitles(std::make_shared<media::Subtitles>(std::move(*track))));
  const auto end = std::chrono::steady_clock::now() + 5s;
  while (host.session.status().phase != media::Phase::paused) {
    CHECK(std::chrono::steady_clock::now() < end);
    std::this_thread::sleep_for(1ms);
  }
  const auto node = [&](std::string_view name) {
    const auto frame = observer.latest(w);
    for (const auto& item : frame->nodes) if (item.name == name) return item;
    return NodeSample{};
  };
  const auto click = [&](Point at) {
    for (bool press : {true, false}) w.dispatch_pointer_button(MouseButton::left, press, at);
    w.draw_frame();
  };
  w.draw_frame();
  const auto windowed = player.video_bounds();
  const auto bar = player.seek_bounds();
  const auto source = player.playback().source;
  CHECK(windowed.size.height == 492 && player.uploads() == 1 && node("Play").element_id);
  player.set_immersive(true);
  w.draw_frame();
  const auto full = player.video_bounds();
  CHECK(full.size.width == 600 && full.size.height == 600 && full.origin.x == 150);
  CHECK(!player.seek_bounds().size.width && !player.volume_bounds().size.width);
  CHECK(!node("Play").element_id && node("Show controls").enabled && node("Subtitle").bounds);
  const auto bottom = node("Subtitle").bounds->origin.y;
  // A click in the previous seek bar must reveal the overlay, not seek.
  click({bar.origin.x + 60, bar.origin.y + 5});
  CHECK(node("Play").element_id && player.seek_bounds().size.width && !player.preview());
  CHECK(node("Subtitle").bounds && node("Subtitle").bounds->origin.y < bottom);
  CHECK(player.playback().position == 0s && player.video_bounds().size.height == 600);
  click({450, 200});
  CHECK(!node("Play").element_id && node("Show controls").element_id);
  w.dispatch_keystroke({.key_code = 'C'});
  w.draw_frame();
  CHECK(player.subtitle().empty() && !node("Subtitle").element_id);
  const auto reveal = node("Show controls").element_id;
  CHECK(reveal && w.dispatch_platform_event(AccessibilityActionRequested{
      .kind = AccessibilityActionKind::invoke, .element_id = reveal->value}));
  w.draw_frame();
  CHECK(node("Play").element_id && node("Show subtitles").element_id);
  player.set_immersive(false);
  w.draw_frame();
  CHECK(player.video_bounds().size.height == windowed.size.height && node("Play").element_id);
  CHECK(player.playback().source == source && player.playback().position == 0s && player.uploads() == 1);
  return 0;
}
