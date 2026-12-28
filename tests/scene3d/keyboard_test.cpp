#include "../../examples/scene3d/scene.hpp"
#include "probe_image.hpp"
#include "cgpui/ui/paint.hpp"
#include "cgpui/ui/runtime_context.hpp"
#include "cgpui/ui/test_app.hpp"

#include <algorithm>
#include <cmath>
#include <iostream>
#include <string_view>
#include <utility>

#define CHECK(...) do { if (!(__VA_ARGS__)) { std::cerr << __LINE__ << ": " #__VA_ARGS__ "\n"; return 1; } } while (false)

int main() {
  using namespace cgpui;
  using lab::scene3d::probe::offset;
  TestApp app;
  FrameObserver observer(app);
  auto w = app.open_window(WindowOptions{}.size(840, 580), std::make_unique<lab::scene3d::Scene>(true));
  w.dispatch_window_focus(true);
  w.draw_frame();
  auto& scene = *w.root_view_as<lab::scene3d::Scene>();
  auto& view = scene.model;
  CHECK(scene.ready && view.pass() && w.input_state().keyboard_focus_element_owner);
  const auto owner = *w.input_state().keyboard_focus_element_owner;
  const auto reports = [&](std::string_view text) {
    const auto frame = observer.latest(w);
    return frame && std::ranges::any_of(frame->nodes, [&](const NodeSample& node) {
      return node.element_id == owner && node.focused && node.name == "3D scene" && node.value.contains(text);
    });
  };
  const auto press = [&](unsigned code, bool shift = false) {
    w.dispatch_keystroke({.key_code = code, .modifiers = {.shift = shift}});
    w.draw_frame();
  };
  const auto passes = [&](KeyboardModifiers mods = {}, bool repeated = false) {
    bool consumed = false;
    w.window().with_context([&](const WindowRuntimeContext& cx) {
      consumed = view.handle_event(KeyboardKey{.key_code = 'N', .modifiers = mods, .repeated = repeated}, cx).consumed;
    });
    return !consumed;
  };
  const auto decoration = [&](const ScenePass::Handle& pass) {
    PaintList list;
    return view.pass() == pass && view.paint(list) && list.image_uploads().empty() &&
           list.image_invalidations().empty() && list.commands().size() == 1 &&
           list.commands().front().image.scene == pass;
  };
  const auto initial = view.pass();
  CHECK(!view.selected() && reports("N next"));
  w.release_focus(owner);
  CHECK(passes());
  w.focus(owner);
  w.dispatch_window_focus(false);
  CHECK(passes());
  w.dispatch_window_focus(true);
  CHECK(w.dispatch_platform_event(ImeComposition{.text = "ni"}));
  w.draw_frame();
  CHECK(passes() && !view.selected());
  CHECK(w.dispatch_platform_event(ImeComposition{.phase = ImeCompositionPhase::cancel}));
  CHECK(passes({.alt = true}) && passes({.super = true}) && passes({.control = true}) && passes({}, true));
  w.window().with_context([&](const WindowRuntimeContext& cx) { cx.capture_pointer(owner); });
  CHECK(w.input_state().pointer_captured && passes());
  w.window().with_context([&](const WindowRuntimeContext& cx) { cx.release_pointer(owner); });
  CHECK(!view.selected() && decoration(initial));

  press('N', true);
  CHECK(view.selected() == 2 && reports("Object 2, 2 of 2") && decoration(initial));
  press('N');
  CHECK(view.selected() == 1 && decoration(initial));
  press('N');
  CHECK(view.selected() == 2 && decoration(initial));
  press(27);
  CHECK(!view.selected() && !reports("Object 2") && decoration(initial));
  press('N');
  CHECK(view.selected() == 1 && decoration(initial));
  const auto right = offset(view.bounds(), .11F, 0);
  CHECK(view.pick(right) == 2);
  w.dispatch_pointer_button(MouseButton::left, true, right);
  CHECK(w.input_state().pointer_captured && passes() && view.selected() == 1);
  w.dispatch_pointer_button(MouseButton::left, false, right);
  CHECK(view.selected() == 2);
  press('N');
  CHECK(view.selected() == 1);
  press('C');
  CHECK(scene.clipped);
  w.dispatch_pointer_button(MouseButton::left, true, right);
  w.dispatch_pointer_button(MouseButton::left, false, right);
  CHECK(view.selected() == 1); // The clipped half cannot be clicked.
  press('N');
  CHECK(view.selected() == 2 && reports("Object 2") && decoration(initial));
  press('R');
  CHECK(scene.reversed && view.pass() != initial && !view.selected());
  const auto reversed = view.pass();
  w.simulate_resize({1680, 1160}, {2});
  w.draw_frame();
  CHECK(scene.ready && w.scale().value == 2 && decoration(reversed));
  press('N');
  CHECK(view.selected() == 2 && reports("Object 2, 1 of 2") && decoration(reversed));
  press('N');
  CHECK(view.selected() == 1 && decoration(reversed));

  press(33);
  const auto closer = view.camera().distance;
  CHECK(closer < 4 && view.pass() != reversed && view.selected() == 1);
  CHECK(view.pass()->vertices.data() == reversed->vertices.data());
  press(33);
  CHECK(std::abs(view.camera().distance - closer * closer / 4) < 1e-5F);
  press(34);
  CHECK(std::abs(view.camera().distance - closer) < 1e-5F && view.camera().yaw == 0 && view.camera().pitch == 0);
  press(39);
  CHECK(view.camera().yaw > 0 && view.selected() == 1);
  const auto orbited = view.pass();
  press(27);
  CHECK(!view.selected() && decoration(orbited) && view.camera().yaw > 0);
  press('N');
  CHECK(view.selected() == 2 && decoration(orbited));
  press(36);
  CHECK(!view.selected() && view.camera().yaw == 0 && view.camera().distance == 4);
  CHECK(view.set_camera({.distance = 0.26F}));
  press(33);
  CHECK(view.camera().distance == .25F);
  CHECK(view.set_camera({.distance = 99}));
  press(34);
  CHECK(view.camera().distance == 100);
  press(36);

  // Non-contiguous IDs, third mesh entirely behind the eye. Traversal
  // follows model order, not sorted IDs, visible pixels or the last click.
  auto meshes = lab::scene3d::intersection(false);
  meshes[0].id = 91;
  meshes[1].id = 6;
  auto hidden = meshes.front();
  hidden.id = 33;
  for (auto& vertex : hidden.vertices) vertex.position[2] += 10;
  meshes.push_back(std::move(hidden));
  CHECK(view.set_meshes(std::move(meshes)) && view.pick(right) == 6);
  w.draw_frame();
  const auto sparse = view.pass();
  press('N');
  CHECK(view.selected() == 91);
  press('N', true);
  CHECK(view.selected() == 33 && reports("Object 33, 3 of 3") && decoration(sparse));
  press('N', true);
  CHECK(view.selected() == 6);
  press('N');
  CHECK(view.selected() == 33 && decoration(sparse));
  w.simulate_resize({300, 260}, {1});
  w.draw_frame();
  CHECK(!scene.ready && passes() && view.selected() == 33);
  return 0;
}
