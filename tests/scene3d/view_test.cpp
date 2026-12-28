#include "cgpui/scene3d/view.hpp"
#include "cgpui/ui/observation/observer.hpp"
#include "cgpui/ui/runtime_context.hpp"
#include "cgpui/ui/test_app.hpp"

#include <algorithm>
#include <cmath>
#include <iostream>
#include <limits>
#include <numbers>

namespace {
using namespace cgpui;
using namespace cgpui::scene3d;

#define CHECK(...) do { if (!(__VA_ARGS__)) { std::cerr << __LINE__ << ": " #__VA_ARGS__ "\n"; return false; } } while (false)

constexpr Rect viewport{{16, 22}, {320, 180}};
constexpr Point center{176, 112};

Mesh triangle(std::uint32_t id, float z) {
  const auto v = [z](float x, float y) { return SceneVertex{{x, y, z}, {0, 0, 1}, {1, 0, 0}}; };
  return {id, {v(-1, -1), v(1, -1), v(0, 1)}, {0, 1, 2}};
}

bool geometry() {
  SceneView view({88});
  const auto front = triangle(7, 1);
  auto back = triangle(13, -1);
  back.indices = {2, 1, 0};
  CHECK(view.set_meshes({front, back}) && view.layout(viewport, {1.5F}));
  CHECK(view.pick(center) == 7 && !view.pick({16, 22}) && !view.pick({336, 112}));
  CHECK(view.set_meshes({back, front}) && view.pick(center) == 7);
  const auto first = view.pass();
  CHECK(first && first->indices == std::vector<std::uint32_t>{2, 1, 0, 3, 4, 5});
  const auto& m = first->clip_from_world;
  CHECK(std::abs(m[5] - 2.41421356F) < 1e-5F && std::abs(m[0] / m[5] - 0.5625F) < 1e-5F);
  CHECK(m[14] == -1 && m[15] == 4 && m[11] > 0 && m[11] < 4);
  PaintList list;
  list.push_clip({{22, 24}, {300, 120}});
  CHECK(view.paint(list));
  list.pop_clip();
  CHECK(list.commands().size() == 1 && list.image_uploads().empty() && list.image_invalidations().empty());
  const auto& cmd = list.commands().front();
  CHECK(cmd.kind == PaintCommandKind::image && cmd.clip_rect && cmd.clip_rect->origin.x == 22);
  CHECK(cmd.image.scene == first && cmd.image.asset.id.value == 88 && !cmd.image.asset.byte_size);
  CHECK(cmd.image.asset.pixel_width == 480 && cmd.image.asset.pixel_height == 270);
  CHECK(view.layout({{0, 0}, {640, 360}}, {2}) && view.pass() == first && !view.set_camera(view.camera()));
  CHECK(view.layout({{}, {300, 300}}) && view.pass() != first);
  CHECK(first->vertices.data() == view.pass()->vertices.data() && first->indices.data() == view.pass()->indices.data());
  CHECK(view.layout(viewport) && view.set_camera({.yaw = std::numbers::pi_v<float>}));
  CHECK(view.pick(center) == 13 && view.reset() && view.pick(center) == 7);
  CHECK(view.set_meshes({triangle(1, 4.2F), triangle(2, 3.99F), triangle(3, -197)}));
  CHECK(!view.pick(center)); // Behind the eye or outside the near/far planes.
  auto offset = triangle(23, 0);
  for (auto& v : offset.vertices) {
    v.position[0] = v.position[0] * 0.1F + 0.65F;
    v.position[1] = v.position[1] * 0.1F + 0.55F;
  }
  CHECK(view.set_meshes({offset}) && view.pick({211, 82}) == 23 && !view.pick(center));
  return true;
}

bool invalid() {
  SceneView view({1});
  const auto good = triangle(7, 0);
  CHECK(view.set_meshes({good}) && view.layout(viewport));
  const auto saved = view.pass();
  const auto nan = std::numeric_limits<float>::quiet_NaN();
  auto local = triangle(8, 1);
  local.indices = {1, 2, 3}; // In range only after flattening with a second mesh.
  CHECK(!view.set_meshes({local, good}) && !view.set_meshes({good, good}) && !view.set_meshes({triangle(0, 0)}));
  CHECK(!view.set_meshes({}) && !view.set_meshes({triangle(8, nan)}) && !view.set_meshes({good}, {1, 1, 1, 0}));
  CHECK(!view.set_camera({.pitch = nan}) && !view.set_camera({.distance = 0}) && view.pass() == saved);
  CHECK(!view.layout(viewport, {nan}) && !view.pick(center) && !view.bounds().size.width);
  CHECK(!view.layout(viewport, {14}) && !view.layout({{nan, 0}, {1, 2}}));
  PaintList list;
  CHECK(!view.paint(list) && list.commands().empty() && view.layout(viewport) && view.pass() == saved);
  CHECK(view.set_camera({.pitch = 10, .distance = 1000}) && view.camera().pitch == 1.55F);
  CHECK(view.camera().distance == 100 && view.set_camera({.distance = 0.01F}) && view.camera().distance == 0.25F);
  return true;
}

// TestApp only routes input here. The real image command and GPU pass
// are checked separately rather than presenting through a fake backend.
class Host final : public View {
 public:
  SceneView scene{{33}};
  AnyElement render(ViewContext& cx) override {
    scene.layout(viewport, cx.scale);
    WidgetTreeBuilder tree(cx);
    scene.append_elements(tree, tree.root(), true);
    tree.add(tree.root(), WidgetNode{.name = "Overlay", .bounds = {{24, 26}, {40, 40}},
                                    .hit_testable = true, .z_order = 1});
    tree.install(cx);
    return {};
  }
  void paint(PaintList&, Size) override {}
  EventResult handle_event(const PlatformEvent& event, const ViewContext& cx) override {
    return scene.handle_event(event, cx);
  }
};

bool interaction() {
  TestApp app;
  FrameObserver observer(app);
  auto w = app.open_window(WindowOptions{}.size(400, 280), std::make_unique<Host>());
  auto& view = w.root_view_as<Host>()->scene;
  CHECK(view.set_meshes({triangle(7, 0)}));
  w.draw_frame();
  const auto pass = view.pass();
  w.dispatch_pointer_scroll({0, 1}, {35, 35});
  CHECK(view.pass() == pass);
  w.dispatch_pointer_button(MouseButton::left, true, center);
  CHECK(w.input_state().pointer_captured);
  w.dispatch_pointer_button(MouseButton::left, false, center);
  w.draw_frame();
  CHECK(!w.input_state().pointer_captured && view.selected() == 7 && view.pass() == pass);
  const auto frame = observer.latest(w);
  CHECK(frame);
  const auto item = std::ranges::find(frame->nodes, "3D scene", &NodeSample::name);
  CHECK(item != frame->nodes.end() && item->focusable && item->value.starts_with("Object 7, 1 of 1."));
  w.dispatch_pointer_button(MouseButton::left, true, center);
  w.dispatch_pointer_move({340, 80});
  CHECK(view.camera().yaw != 0 && view.camera().pitch != 0 && view.pass() != pass);
  w.dispatch_keystroke({.key_code = 27});
  CHECK(!w.input_state().pointer_captured && view.camera().yaw == 0 && view.camera().pitch == 0);
  // The physical button is still down, but Esc has ended this view's
  // gesture. A stale drag flag must not lock the camera controls.
  w.dispatch_pointer_scroll({0, 1}, center);
  CHECK(view.camera().distance < 4);
  w.dispatch_keystroke({.key_code = 39});
  CHECK(view.camera().yaw > 0);
  w.dispatch_keystroke({.key_code = 36});
  CHECK(view.camera().yaw == 0 && view.camera().distance == 4 && !view.selected());
  w.dispatch_pointer_button(MouseButton::left, false, center);
  CHECK(!view.selected() && !w.input_state().dragging);
  w.dispatch_pointer_button(MouseButton::left, true, center);
  CHECK(view.set_meshes({triangle(9, 0)}));
  w.dispatch_pointer_button(MouseButton::left, false, center);
  CHECK(!view.selected() && !w.input_state().pointer_captured && view.pick(center) == 9);
  return true;
}
} // namespace

int main() {
  return geometry() && invalid() && interaction() ? 0 : 1;
}
