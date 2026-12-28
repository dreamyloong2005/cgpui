#include "view_internal.hpp"

#include <cmath>
#include <string>
#include <utility>

namespace cgpui::scene3d {

bool SceneView::State::keyboard(const KeyboardKey& key, bool focused) {
  const auto& mods = key.modifiers;
  if (key.action != KeyAction::pressed || mods.control || mods.super || mods.alt) return false;
  auto next = camera;
  switch (key.key_code) {
    case 'N': {
      if (!focused || key.repeated) return false;
      // Browse the entire model in submission order, including occluded
      // meshes. A click already resolved the same index in the depth test.
      const auto count = model->mesh_count();
      if (!selected_index) selected_index = mods.shift ? count - 1 : 0;
      else if (mods.shift) selected_index = *selected_index ? *selected_index - 1 : count - 1;
      else selected_index = (*selected_index + 1) % count;
      return true;
    }
    case 27:
      if (!focused || mods.shift || key.repeated || !selected_index) return false;
      selected_index.reset();
      return true;
    case 33: case 34:
      if (!focused || mods.shift) return false;
      next.distance *= std::exp2(key.key_code == 33 ? -0.25F : 0.25F);
      break;
    case 37: next.yaw -= 0.12F; break;
    case 39: next.yaw += 0.12F; break;
    case 38: next.pitch += 0.12F; break;
    case 40: next.pitch -= 0.12F; break;
    case 36: next = {}; selected_index.reset(); break;
    default: return false;
  }
  update_camera(next, aspect);
  return true;
}

void SceneView::append_elements(WidgetTreeBuilder& builder, WidgetTreeBuilder::NodeHandle parent, bool focus) {
  auto& s = *state_;
  if (!s.pass || s.bounds.size.width <= 0) return;
  if (builder.focused_element() != s.element) s.preedit = false;
  const auto count = std::to_string(s.model->mesh_count());
  auto value = "No selection, " + count + " objects";
  if (const auto id = selected())
    value = "Object " + std::to_string(*id) + ", " + std::to_string(*s.selected_index + 1) + " of " + count;
  value += ". N next, Shift+N previous in model. Esc clear, arrows orbit, PgUp/PgDn zoom, Home reset";
  builder.add(parent, WidgetNode{
      .name = "3D scene", .value = std::move(value),
      .bounds = s.bounds, .focusable = true, .hit_testable = true, .cursor = CursorShape::resize_all},
      true, &s.element);
  if (focus) builder.request_focus(&s.element);
}

} // namespace cgpui::scene3d
