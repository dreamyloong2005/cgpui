#include "map_internal.hpp"

#include <algorithm>
#include <iterator>
#include <utility>

namespace cgpui::maps {
namespace {

std::string identity(const OverlayItem& item) {
  const auto kind = item.shape == Shape::marker ? "Marker #" : item.shape == Shape::line ? "Line #" : "Region #";
  return kind + std::to_string(item.id);
}

} // namespace

std::string Map::State::caption(const OverlayItem& item) {
  auto text = identity(item);
  if (!item.name.empty()) text += ": " + item.name;
  return text;
}

bool Map::State::step_selection(bool reverse) {
  // OverlayLayer lays out all world copies of one feature consecutively.
  // Start from the live selection (including pointer and Invoke changes),
  // never a retained index into a previous projection.
  const auto items = layer.visible();
  if (items.empty()) return false;
  const auto it = std::ranges::find(items, selection.value_or(0), &OverlayItem::id);
  if (reverse) {
    selection = it == items.begin() ? items.back().id : std::prev(it)->id;
  } else {
    auto next = it;
    while (next != items.end() && next->id == selection) ++next;
    selection = next == items.end() ? items.front().id : next->id;
  }
  return true;
}

void Map::append_elements(WidgetTreeBuilder& builder, WidgetTreeBuilder::NodeHandle parent, bool focus) {
  auto& s = *state_;
  if (!s.ready) return;
  if (builder.focused_element() != s.element) s.preedit = false;
  const auto center = s.rendered.center();
  auto value = std::to_string(center.lon) + ", " + std::to_string(center.lat) +
      ", zoom " + std::to_string(s.rendered.zoom());
  const auto items = s.layer.visible();
  std::uint64_t last = 0;
  std::size_t index = 0, count = 0;
  for (const auto& item : items) {
    if (last == item.id) continue;
    last = item.id;
    ++count;
    if (item.id == s.selection) {
      value += ". " + State::caption(item);
      index = count;
    }
  }
  if (index) value += ", " + std::to_string(index) + " of " + std::to_string(count);
  else {
    if (s.selection) value += ". Selected #" + std::to_string(*s.selection) + " offscreen";
    value += ". Visible features: " + std::to_string(count);
  }
  if (count) value += ". N next, Shift+N previous";
  if (s.selection) value += ". Esc clear";
  if (const auto error = visible_error(); !error.empty()) value += ". " + error + ", R to retry";
  const auto root = builder.add(parent, WidgetNode{
      .name = "Map", .value = std::move(value), .bounds = s.rendered.bounds(),
      .focusable = true, .hit_testable = true, .cursor = CursorShape::resize_all}, true, &s.element);
  if (focus) builder.request_focus(&s.element);
  for (const auto& item : items) {
    WidgetNode node{.role = AccessibilityRole::button, .name = item.name, .value = identity(item),
        .patterns = {.invokable = true, .selected = item.id == s.selection}, .bounds = item.bounds};
    if (node.name.empty()) node.name = std::move(node.value);
    node.on_action = [weak = std::weak_ptr<State>(state_), owner = s.owner, epoch = s.feature_epoch, id = item.id](
                         const AccessibilityActionRequested& e) {
      const auto state = weak.lock();
      if (!state || !state->ready || state->owner != owner || state->feature_epoch != epoch ||
          e.kind != AccessibilityActionKind::invoke ||
          std::ranges::find(state->layer.visible(), id, &OverlayItem::id) == state->layer.visible().end())
        return EventResult::unhandled();
      state->selection = id;
      return EventResult::consumed_event();
    };
    builder.add(root, std::move(node));
  }
  builder.add(root, WidgetNode{.name = "Attribution", .value = s.credit, .bounds = s.credit_box()});
}

} // namespace cgpui::maps
