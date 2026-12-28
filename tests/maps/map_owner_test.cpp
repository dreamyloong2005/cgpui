#include "cgpui/maps/map.hpp"
#include "cgpui/ui/paint.hpp"
#include "cgpui/ui/runtime_context.hpp"
#include "cgpui/ui/test_app.hpp"

#include <algorithm>
#include <iostream>

#define CHECK(...) do { if (!(__VA_ARGS__)) { std::cerr << __LINE__ << ": " #__VA_ARGS__ "\n"; return 1; } } while (false)

namespace {
using namespace cgpui;

struct EmptyView final : View {
  void paint(PaintList&, Size) override {}
};

struct Offline final : maps::TileSource {
  std::string attribution() const override { return "Test survey"; }
  resources::ImageResult load(maps::TileId, std::stop_token) const override {
    return std::unexpected("No basemap");
  }
};
} // namespace

int main() {
  TestApp app;
  const auto a = app.open_window(WindowOptions{}.size(320, 200), std::make_unique<EmptyView>());
  const auto b = app.open_window(WindowOptions{}.size(320, 200), std::make_unique<EmptyView>());
  constexpr ImageAssetId overlay{700};
  maps::Map map(overlay, std::make_shared<Offline>());
  CHECK(map.add({1, maps::Shape::marker, "Center", {{0, 0}}, {1, 0, 0, 1}}));
  const auto frame = [&](const TestAppWindow& window, bool upload, int offset = 0) {
    bool ready = false;
    window.window().with_context([&](WindowRuntimeContext cx) {
      cx.frame_index += offset;
      ready = map.layout({{}, cx.viewport_size}, cx);
      WidgetTreeBuilder tree(cx);
      map.append_elements(tree, tree.root());
      tree.install(cx);
    });
    if (!ready) return false;
    PaintList list;
    map.paint(list, {});
    const auto draws = std::ranges::count_if(list.commands(), [&](const auto& cmd) {
      return cmd.kind == PaintCommandKind::image && cmd.image.asset.id == overlay;
    });
    const auto uploads = std::ranges::count_if(list.image_uploads(), [&](const auto* asset) {
      return asset->id == overlay && !asset->bitmap.pixels.empty();
    });
    return draws == 1 && uploads == int(upload) &&
           std::ranges::count(list.image_invalidations(), overlay) == int(upload);
  };
  CHECK(frame(a, true) && frame(a, false));
  const auto press = [&](const TestAppWindow& window) {
    bool consumed = false;
    window.window().with_context([&](const WindowRuntimeContext& cx) {
      consumed = map.handle_event(PointerButton{MouseButton::left, true, 1, {140, 80}}, cx).consumed;
    });
    return consumed;
  };
  CHECK(press(a) && a.input_state().pointer_captured);
  // Same geometry, scale and camera. No intermediate hide or request_upload.
  CHECK(frame(b, true) && frame(b, false));
  CHECK(!a.input_state().pointer_captured && !a.input_state().keyboard_focus_element_owner);
  CHECK(!press(a));
  a.window().with_context([&](const WindowRuntimeContext& cx) { (void)map.layout({}, cx); });
  CHECK(map.stats().visible && frame(b, false));
  // The old window still has its element tree and the same feature ID.
  const auto invoke = [](const TestAppWindow& window) {
    ElementId center{};
    window.window().with_context([&](const WindowRuntimeContext& cx) {
      const auto tree = cx.accessibility_snapshot();
      for (const auto& node : tree.nodes) if (node.name == "Center") center = node.element_id;
    });
    return center.value && window.dispatch_platform_event(AccessibilityActionRequested{
        .kind = AccessibilityActionKind::invoke, .element_id = center.value});
  };
  CHECK(invoke(a) && !map.selected());
  CHECK(invoke(b) && map.selected() == 1);
  // A keyboard change is only a paint decoration. Do not invalidate
  // the overlay, even with a same-size transfer between windows.
  const auto focus = [](const TestAppWindow& window) {
    window.dispatch_window_focus(true);
    window.window().with_context([&](const WindowRuntimeContext& cx) {
      const auto tree = cx.accessibility_snapshot();
      for (const auto& node : tree.nodes) if (node.name == "Map") cx.focus(node.element_id);
    });
  };
  const auto key = [&](const TestAppWindow& window, unsigned code) {
    bool consumed = false;
    window.window().with_context([&](const WindowRuntimeContext& cx) {
      consumed = map.handle_event(KeyboardKey{.key_code = code}, cx).consumed;
    });
    return consumed;
  };
  focus(b);
  CHECK(key(b, 27) && !map.selected() && frame(b, false));
  CHECK(key(b, 'N') && map.selected() == 1 && frame(b, false));
  // The host may clear and repopulate before it next installs a tree.
  // Never retarget the old feature's action to a new one with the same ID.
  map.clear_features();
  CHECK(map.add({1, maps::Shape::marker, "Center", {{0, 0}}, {0, 1, 0, 1}}));
  b.window().with_context([&](const WindowRuntimeContext& cx) { (void)map.layout({{}, cx.viewport_size}, cx); });
  CHECK(invoke(b) && !map.selected());
  CHECK(frame(b, true) && invoke(b) && map.selected() == 1);
  CHECK(b.dispatch_platform_event(WindowCloseRequested{}) && !b.active());
  CHECK(frame(a, true) && frame(a, false));
  // The overlay is outside the tile pool. Identical bounds and camera
  // still require a replay after other panels painted for a long time.
  CHECK(frame(a, true, 129) && frame(a, false, 130));

  // The feature covers the whole viewport. An outline expanded beyond
  // the clipped feature would itself disappear under the viewport clip.
  map.clear_features();
  CHECK(map.add({2, maps::Shape::region, "Reserve", {{-60, -45}, {60, -45}, {60, 45}, {-60, 45}},
                 {0, 1, 0, 1}}));
  CHECK(map.camera().set({0, 0}, 4) && frame(a, true));
  focus(a);
  CHECK(key(a, 'N') && map.selected() == 2 && frame(a, false));
  PaintList paint;
  map.paint(paint, {});
  const auto outline = std::ranges::find_if(paint.commands(), [](const PaintCommand& cmd) {
    return cmd.kind == PaintCommandKind::rounded_rect && !cmd.rounded_rect.fill_enabled;
  });
  CHECK(outline != paint.commands().end() && outline->clip_rect);
  const auto [p, size] = outline->rounded_rect.rect;
  const auto [origin, box] = *outline->clip_rect;
  CHECK(p.x == origin.x && p.y == origin.y && size.width == box.width && size.height == box.height);
  return 0;
}
