#include "probe_pixels.hpp"
#include "cgpui/ui/test_app.hpp"
#include "cgpui/ui/paint.hpp"

#include <algorithm>
#include <iostream>

namespace {
using namespace cgpui;
using lab::scene3d::Scene;
using lab::scene3d::probe::offset;

#define CHECK(...) do { if (!(__VA_ARGS__)) { std::cerr << __LINE__ << ": " #__VA_ARGS__ "\n"; return false; } } while (false)

bool exercise_lab() {
  TestApp app;
  FrameObserver observer(app);
  auto window = app.open_window(WindowOptions{}.size(840, 580), std::make_unique<Scene>(true));
  auto& scene = *window.root_view_as<Scene>();
  const auto click = [&](Point point) {
    window.dispatch_pointer_button(MouseButton::left, true, point);
    window.dispatch_pointer_button(MouseButton::left, false, point);
    window.draw_frame();
  };
  window.draw_frame();
  CHECK(scene.ready);
  const auto box = scene.model.bounds();
  const auto left = offset(box, -.11F, 0), right = offset(box, .11F, 0);
  auto pass = scene.model.pass();
  CHECK(pass && pass->indices.size() == 42 && pass->vertices.size() == 28);
  app.run_until_parked();
  const auto presented = window.render_snapshot().present_count;
  app.advance_time_until_parked(60'000);
  CHECK(presented && presented == window.render_snapshot().present_count && scene.model.pass() == pass);
  CHECK(scene.model.pick(left) == 1 && scene.model.pick(right) == 2);
  click(left);
  CHECK(scene.model.selected() == 1);
  click({scene.options.origin.x + 5, scene.options.origin.y + 8});
  CHECK(scene.menu);
  const auto frame = observer.latest(window);
  CHECK(frame && std::ranges::find(frame->nodes, "Clip right half", &NodeSample::name) != frame->nodes.end());
  const Point row{scene.popover.origin.x + 26, scene.popover.origin.y + 85};
  window.dispatch_pointer_scroll({0, 1}, row);
  click(row);
  CHECK(!scene.menu && scene.clipped && pass == scene.model.pass());
  click(right);
  window.dispatch_pointer_scroll({0, 1}, right);
  CHECK(!window.input_state().pointer_captured && scene.model.selected() == 1 && scene.model.pass() == pass);
  window.dispatch_keystroke({.key_code = 'V'});
  window.draw_frame();
  PaintList list;
  scene.paint(list, window.viewport_size());
  const auto commands = list.commands();
  const auto draw = std::ranges::find(commands, PaintCommandKind::image, &PaintCommand::kind);
  CHECK(draw != commands.end() && draw->image.scene == pass && draw->clip_rect && list.image_uploads().empty());
  CHECK(draw->clip_rect->size.width == box.size.width / 2 && draw->metadata.opacity == .38F);
  CHECK(!pass->renders() && !pass->reuses()); // TestApp is not a GPU backend.
  window.dispatch_keystroke({.key_code = 'R'});
  window.draw_frame();
  CHECK(scene.reversed && pass != scene.model.pass() && !scene.model.selected());
  CHECK(scene.model.pick(left) == 1 && scene.model.pick(right) == 2);
  pass = scene.model.pass();
  window.simulate_resize({1680, 1160}, {2});
  window.draw_frame();
  CHECK(scene.ready && scene.model.pass() == pass && window.scale().value == 2);
  PaintList scaled;
  CHECK(scene.model.paint(scaled) && scaled.commands()[0].image.asset.pixel_width == 2 * box.size.width);
  window.simulate_resize({300, 260}, {1});
  window.draw_frame();
  CHECK(!scene.ready && !scene.model.pick(left));
  window.simulate_resize({840, 580}, {1});
  window.draw_frame();
  CHECK(scene.ready && scene.model.pass() == pass);
  return true;
}
} // namespace

int main() { return exercise_lab() ? 0 : 1; }
