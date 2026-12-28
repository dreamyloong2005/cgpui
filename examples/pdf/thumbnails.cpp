#include "scene.hpp"

#include "cgpui/ui/runtime_context.hpp"

#include <algorithm>
#include <cmath>
#include <utility>

namespace lab::pdf {
using namespace cgpui;
namespace {

bool fits(Size size) {
  return size.width >= 320 && size.width <= 65536 && size.height >= 320 && size.height <= 65536;
}

} // namespace

Rect Scene::Thumbnails::row(std::uint32_t index) const {
  return {{box.origin.x + 10, box.origin.y + 46 + index * stride}, {199, stride - 6}};
}

void Scene::close_thumbnails() {
  thumbnails_.reset();
  reader.set_thumbnails(0, 0);
  first_ = true;
}

void Scene::plan_thumbnails(Size viewport) {
  if (!thumbnails_) return;
  const auto s = reader.status();
  if (!fits(viewport) || searching_ || outlining_ || !s.pages || s.generation != generation_) {
    close_thumbnails();
    return;
  }
  auto& p = *thumbnails_;
  p.box = {{viewport.width - 239, 78}, {219, viewport.height - 130}};
  const auto available = p.box.size.height - 84;
  const auto count = std::min(s.pages, std::clamp(static_cast<std::uint32_t>(available / 110), 1u, 5u));
  p.stride = std::min(164.0F, available / count);
  // A wheel gesture browses independently. Follow the document again
  // when its anchor changes, not every time an image finishes loading.
  if (p.anchor != s.page || p.count != count) {
    p.anchor = s.page;
    p.scroll = std::clamp(p.scroll, std::max(0.0, s.page + 1.0 - count), double(s.page));
  }
  p.scroll = std::clamp(p.scroll, 0.0, double(s.pages - count));
  p.first = static_cast<std::uint32_t>(std::round(p.scroll));
  p.count = count;
  reader.set_thumbnails(p.first, p.count);
}

void Scene::install_thumbnails(WidgetTreeBuilder& builder) {
  auto& p = *thumbnails_;
  const auto s = reader.status();
  const auto panel = builder.add(builder.root(), WidgetNode{.name = "PDF thumbnails",
      .value = "Page " + std::to_string(s.page + 1) + " of " + std::to_string(s.pages),
      .bounds = p.box, .focusable = true, .hit_testable = true, .z_order = 1}, true, &p.id);
  if (std::exchange(p.focus, false)) builder.request_focus(&p.id);
  for (std::uint32_t i = 0; i < p.count; ++i) {
    const auto page = p.first + i;
    const auto current = page == s.page;
    builder.add(panel, WidgetNode{.role = AccessibilityRole::list_item,
        .name = "Thumbnail " + std::to_string(page + 1), .value = current ? "Current page" : "",
        .patterns = {.invokable = true, .selected = current}, .bounds = p.row(i),
        .hit_testable = true, .cursor = CursorShape::pointing_hand,
        .on_action = [this, page, generation = s.generation](const AccessibilityActionRequested& action) {
          if ((action.kind != AccessibilityActionKind::invoke && action.kind != AccessibilityActionKind::select) ||
              !thumbnails_ || blurred_ || searching_ || outlining_ || reader.status().generation != generation ||
              page < thumbnails_->first || page >= thumbnails_->first + thumbnails_->count)
            return EventResult::unhandled();
          reader.go_to(page);
          return EventResult::consumed_event();
        }});
  }
}

bool Scene::thumbnail_input(const PlatformEvent& event, const ViewContext& cx) {
  if (!ready || cx.input_state().pointer_captured) return false;
  const auto* key = std::get_if<KeyboardKey>(&event);
  const auto* button = std::get_if<PointerButton>(&event);
  const auto* wheel = std::get_if<PointerScrolled>(&event);
  if (!key && !button && !wheel) return false;
  if (!thumbnails_ && (!key || key->key_code != 'P')) return false;
  const auto s = reader.status();
  const bool active = !blurred_ && !searching_ && fits(cx.viewport_size) && s.pages && s.generation == generation_;
  const auto owner = cx.input_state().keyboard_focus_element_owner;
  const bool command = key && key->action == KeyAction::pressed && owner &&
      !key->modifiers.control && !key->modifiers.super && !key->modifiers.alt && !key->system;
  if (active && command && (key->key_code == 'P' || (thumbnails_ && key->key_code == 27))) {
    if (key->repeated) return true;
    if (thumbnails_) close_thumbnails();
    else {
      if (outlining_) close_outline();
      thumbnails_.emplace();
    }
    return true;
  }
  if (!thumbnails_) return false;
  auto& p = *thumbnails_;
  // Even the header, blank rows and footer cover the page in small windows.
  if (button && contains(p.box, button->position)) {
    if (active && button->pressed && button->button == MouseButton::left) {
      cx.request_keyboard_focus(p.id);
      for (std::uint32_t i = 0; i < p.count; ++i)
        if (contains(p.row(i), button->position)) reader.go_to(p.first + i);
    }
    return true;
  }
  if (wheel && contains(p.box, wheel->position)) {
    if (active && p.count && std::isfinite(wheel->delta.y)) {
      const double rows = wheel->delta.y / (wheel->precise ? p.stride : 1.0);
      p.scroll = std::clamp(p.scroll - rows, 0.0, double(s.pages - p.count));
    }
    return true;
  }
  if (!active || !command || owner != p.id) return false;
  auto page = s.page;
  switch (key->key_code) {
    case 36: page = 0; break;
    case 35: page = s.pages - 1; break;
    case 37: case 38: page -= page > 0; break;
    case 39: case 40: page += page + 1 < s.pages; break;
    case 33: page -= std::min(page, p.count); break;
    case 34: page = std::min(page + p.count, s.pages - 1); break;
    case 116: reader.retry(); return true;
    default: return false;
  }
  p.anchor.reset(); // Home at page 1 should still reveal it after a wheel gesture.
  reader.go_to(page);
  return true;
}

} // namespace lab::pdf
