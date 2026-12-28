#include "scene.hpp"

#include "cgpui/ui/runtime_context.hpp"

#include <stdexcept>

namespace lab::scene3d {
using namespace cgpui;

Scene::Scene(bool straight) {
  if (!model.set_meshes(intersection(false))) throw std::logic_error("invalid intersection mesh");
  if (!straight) model.set_camera({-.48F, .34F, 4.5F});
}

AnyElement Scene::render(ViewContext& cx) {
  const auto [w, h] = cx.viewport_size;
  const float dx = inset ? 0.14F * w : 18;
  const float dy = inset ? 0.08F * h : 0;
  const Rect viewport{{dx, 62 + dy}, {w - dx * 2, h - 110 - dy * 2}};
  ready = model.layout(w >= 420 && h >= 300 ? viewport : Rect{}, cx.scale);
  if (!ready) menu = false;
  WidgetTreeBuilder tree(cx);
  if (ready) {
    model.append_elements(tree, tree.root(), initial_);
    options = {{w - 134, 14}, {116, 32}};
    const auto button = [&](char key, const char* label, Rect rect, bool active) {
      tree.add(tree.root(), WidgetNode{.role = AccessibilityRole::button, .name = label,
          .patterns = {.invokable = true, .selected = active}, .bounds = rect, .hit_testable = true,
          .z_order = 3, .cursor = CursorShape::pointing_hand,
          .on_action = [this, key](const AccessibilityActionRequested& action) {
            if (action.kind != AccessibilityActionKind::invoke || !ready || (key != 'M' && !menu))
              return EventResult::unhandled();
            toggle(key);
            if (key != 'M') menu = false;
            return EventResult::consumed_event();
          }});
    };
    button('M', "View options", options, menu);
    const auto box = model.bounds();
    if (clipped) tree.add(tree.root(), WidgetNode{.name = "Clipped area",
        .bounds = {{box.origin.x + box.size.width / 2, box.origin.y}, {box.size.width / 2, box.size.height}},
        .hit_testable = true, .z_order = 1});
    popover = {{box.origin.x + box.size.width - 212, box.origin.y + 12}, {200, 144}};
    if (menu) {
      tree.add(tree.root(), WidgetNode{.name = "View menu", .bounds = popover, .hit_testable = true, .z_order = 2});
      const bool active[]{reversed, faded, clipped, inset};
      for (unsigned i = 0; i < keys.size(); ++i)
        button(keys[i], labels[i], {{popover.origin.x + 6, popover.origin.y + 8 + i * 32}, {188, 32}}, active[i]);
    }
  }
  tree.install(cx);
  initial_ = !ready;
  return {};
}

void Scene::toggle(char key) {
  switch (key) {
    case 'R':
      if (model.set_meshes(intersection(!reversed))) reversed = !reversed;
      break;
    case 'V': faded = !faded; break;
    case 'C': clipped = !clipped; break;
    case 'I': inset = !inset; break;
    case 'M': menu = !menu; break;
  }
}

EventResult Scene::handle_event(const PlatformEvent& event, const ViewContext& cx) {
  if (cx.input_state().pointer_captured) return model.handle_event(event, cx);
  if (const auto* key = std::get_if<KeyboardKey>(&event);
      key && key->action == KeyAction::pressed && !key->repeated && !key->modifiers.alt &&
      !key->modifiers.super && !key->modifiers.control && ready) {
    if (key->key_code == 27 && menu) menu = false;
    else if (key->key_code <= 127 && std::string_view("RVCIM").find(char(key->key_code)) != std::string_view::npos)
      toggle(static_cast<char>(key->key_code));
    else return model.handle_event(event, cx);
  } else if (const auto* press = std::get_if<PointerButton>(&event);
             ready && press && press->pressed && press->button == MouseButton::left) {
    if (contains(options, press->position)) toggle('M');
    else if (menu) {
      if (contains({{popover.origin.x + 6, popover.origin.y + 8}, {188, 128}}, press->position)) {
        const auto row = int((press->position.y - popover.origin.y - 8) / 32);
        if (row >= 0 && row < 4) toggle(keys[row]);
      }
      menu = false;
    } else return model.handle_event(event, cx);
  } else return model.handle_event(event, cx);
  cx.request_render();
  return EventResult::consumed_event();
}

} // namespace lab::scene3d
