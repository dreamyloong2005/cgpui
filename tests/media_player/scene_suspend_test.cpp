// TestApp input and a worker with a fixed fake audio clock. No device or OS suspend.
#include "../../examples/media/scene.hpp"
#include "../media/session_output_fixture.hpp"
#include "cgpui/ui/observation/observer.hpp"
#include "cgpui/ui/test_app.hpp"

#include <algorithm>

namespace {
using namespace session_output_fixture;

bool exercise() {
  using namespace cgpui;
  using lab::media::Scene;
  Probe probe;
  TestApp app;
  FrameObserver observer(app);
  auto view = std::make_unique<Scene>("clip", [&](const auto& path, auto) {
    ++probe.decoders;
    return std::make_unique<Clip>(path);
  }, factory(probe));
  auto w = app.open_window(WindowOptions{}.size(900, 660), std::move(view));
  auto& scene = *w.root_view_as<Scene>();
  auto& player = scene.player;
  const auto& p = player.playback();
  const auto settle = [&](Phase phase) {
    const auto until = std::chrono::steady_clock::now() + 5s;
    for (;;) {
      const auto current = scene.session.status();
      if (current.phase == phase && !current.play_pending && !current.gain_pending) break;
      if (current.error || std::chrono::steady_clock::now() >= until) return false;
      std::this_thread::sleep_for(1ms);
    }
    w.draw_frame();
    return p.phase == phase;
  };
  const auto node = [&](std::string_view name) {
    const auto frame = observer.latest(w);
    for (const auto& item : frame->nodes) if (item.name == name) return item;
    return NodeSample{};
  };
  const auto pictures = [&] {
    PaintList list;
    player.paint(list, workbench_theme({}));
    return std::ranges::count(list.commands(), PaintCommandKind::image, &PaintCommand::kind);
  };
  CHECK(settle(Phase::paused) && scene.ready && scene.session.seek(375ms));
  CHECK(settle(Phase::paused) && p.frame && p.frame->pts == 375ms && pictures() == 1);
  const auto source = p.source;
  const auto generation = p.generation;
  const auto uploads = player.uploads();
  w.dispatch_keystroke({.key_code = 'B', .action = KeyAction::released});
  w.dispatch_keystroke({.key_code = 'B', .repeated = true});
  w.dispatch_keystroke({.key_code = 'B', .modifiers = {.control = true}});
  w.dispatch_keystroke({.key_code = 'B', .modifiers = {.shift = true}});
  w.dispatch_keystroke({.key_code = 'B', .modifiers = {.alt = true}});
  w.dispatch_keystroke({.key_code = 'B', .modifiers = {.super = true}});
  CHECK(scene.session.status().generation == generation);
  const auto bar = player.seek_bounds();
  w.dispatch_pointer_button(MouseButton::left, true, {bar.origin.x + 10, bar.origin.y + 10});
  CHECK(w.input_state().pointer_captured && player.preview());
  w.dispatch_keystroke({.key_code = 'B'});
  CHECK(w.input_state().pointer_captured && scene.session.status().generation == generation);
  w.dispatch_keystroke({.key_code = 27});
  CHECK(!w.input_state().pointer_captured && !player.preview());

  w.dispatch_keystroke({.key_code = 'B'});
  CHECK(settle(Phase::suspended) && !scene.ticking() && !p.needs_poll());
  CHECK(p.source == source && p.position == 375ms && !p.frame && !p.wants_play);
  CHECK(player.state_label() == "Suspended" && pictures() == 0 && player.uploads() == uploads);
  CHECK(probe.released == 1 && !probe.starts);
  for (const auto* name : {"Play", "Seek", "Mute", "Volume", "Playback speed"})
    CHECK(node(name).element_id && !node(name).enabled);
  const auto suspended = p.generation;
  for (unsigned key : {32u, 36u, 39u, unsigned('M'), unsigned('R')})
    w.dispatch_keystroke({.key_code = key});
  w.dispatch_keystroke({.key_code = 'B', .repeated = true});
  w.draw_frame();
  CHECK(p.phase == Phase::suspended && p.generation == suspended && !p.muted && p.rate == 1);
  w.dispatch_keystroke({.key_code = 'B'});
  CHECK(settle(Phase::paused) && !scene.ticking() && !p.wants_play && p.generation > suspended);
  CHECK(p.source == source && p.position == 375ms && p.frame && p.frame->pts == 375ms);
  CHECK(pictures() == 1 && player.uploads() == uploads + 1 && node("Play").enabled && node("Seek").enabled);
  CHECK(probe.devices == 2 && !probe.starts && probe.decoders == 1);

  w.dispatch_keystroke({.key_code = 32});
  CHECK(settle(Phase::playing) && scene.ticking() && probe.starts == 1);
  w.dispatch_keystroke({.key_code = 'B'});
  CHECK(settle(Phase::suspended) && !scene.ticking() && p.wants_play && probe.released == 2);
  w.dispatch_keystroke({.key_code = 'B'});
  CHECK(settle(Phase::playing) && scene.ticking() && p.wants_play && p.source == source && p.position == 375ms);
  CHECK(probe.devices == 3 && probe.starts == 2 && !probe.overlap && probe.decoders == 1);
  return true;
}
} // namespace

int main() { return exercise() ? 0 : 1; }
