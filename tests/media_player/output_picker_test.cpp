#include "../../examples/media/scene.hpp"
#include "../media/session_output_fixture.hpp"
#include "output_feed.hpp"
#include "cgpui/ui/observation/observer.hpp"
#include "cgpui/ui/test_app.hpp"

namespace {
using namespace session_output_fixture;

bool exercise() {
  using namespace cgpui;
  using lab::media::Scene;
  Probe system, first, second;
  output_fixture::Feed feed;
  second.offline = true;
  TestApp app;
  FrameObserver observer(app);
  auto options = feed.source([&](Format f, std::string_view id) {
    return factory(id == "a" ? first : second)(f);
  });
  auto scene = std::make_unique<Scene>("clip", [](const auto& name, auto) {
    return std::make_unique<Clip>(name);
  }, factory(system), std::move(options));
  auto& session = scene->session;
  session.set_muted(true);
  auto w = app.open_window(WindowOptions{}.size(640, 480), std::move(scene));
  const auto settle = [&](Phase phase) {
    const auto until = std::chrono::steady_clock::now() + 5s;
    for (;;) {
      const auto p = session.status();
      if (p.phase == phase && !p.play_pending && !p.gain_pending) break;
      if (p.error || std::chrono::steady_clock::now() >= until) return false;
      std::this_thread::sleep_for(1ms);
    }
    w.draw_frame();
    return true;
  };
  const auto picker = [&] {
    const auto frame = observer.latest(w);
    for (const auto& node : frame->nodes) if (node.name == "Next audio output") return node;
    return NodeSample{};
  };
  const auto invoke = [&] {
    const auto id = picker().element_id;
    return id && w.dispatch_platform_event(AccessibilityActionRequested{
        .kind = AccessibilityActionKind::invoke, .element_id = id->value});
  };
  CHECK(settle(Phase::paused) && feed.published.try_acquire_for(5s));
  app.run_until_parked();
  w.draw_frame();
  CHECK(picker().value == "System default" && picker().enabled);
  const auto initial = session.status();
  w.dispatch_keystroke({.key_code = 'D', .repeated = true});
  CHECK(initial.generation == session.status().generation);
  w.dispatch_keystroke({.key_code = 'D'});
  CHECK(settle(Phase::paused) && first.attempts == 1 && first.gain == 0 && picker().value == "Desk");
  CHECK(system.released == 1 && session.play() && settle(Phase::playing));
  CHECK(invoke() && settle(Phase::failed) && session.status().output_lost);
  CHECK(picker().enabled && picker().value == "Headphones" && second.attempts == 1);
  w.dispatch_keystroke({.key_code = 'O'});
  CHECK(settle(Phase::failed) && second.attempts == 2 && system.attempts == 1);
  const auto box = picker().bounds;
  CHECK(box);
  for (bool down : {true, false})
    w.dispatch_pointer_button(MouseButton::left, down, {box->origin.x + 5, box->origin.y + 5});
  CHECK(settle(Phase::paused) && picker().value == "System default" && system.attempts == 2);
  CHECK(session.status().source == initial.source && !session.status().wants_play && !system.starts);
  session.open("silent");
  (void)invoke(); // A stale accessible action must not change the next source.
  CHECK(settle(Phase::paused) && !picker().element_id);
  w.dispatch_keystroke({.key_code = 'D'});
  CHECK(first.attempts == 1 && second.attempts == 2 && system.attempts == 2);
  return true;
}
} // namespace

int main() { return exercise() ? 0 : 1; }
