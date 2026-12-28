#include "scene.hpp"

#include "cgpui/ui/paint.hpp"
#include "cgpui/ui/runtime_context.hpp"

#include <algorithm>
#include <array>
#include <cmath>
#include <utility>
#include <vector>

namespace lab::pdf {
using namespace cgpui;

void Scene::close_outline() {
  outlining_ = focus_outline_ = false;
  if (reader.status().outline.phase == cgpui::pdf::OutlinePhase::loading) reader.clear_outline();
  outline_tree_ = TreeView{};
  outline_label_.clear();
  first_ = true;
}

void Scene::populate_outline() {
  const auto entries = reader.bookmarks();
  std::array<std::size_t, 32> parents{};
  std::vector<std::vector<TreeItem>> children(entries.size() + 1);
  unsigned levels = 1;
  // IDs 1..N match the provider's preorder; 0 is the virtual root.
  for (std::size_t i = 0; i < entries.size(); ++i) {
    const auto& entry = entries[i];
    const auto parent = entry.depth ? parents[entry.depth - 1] : 0;
    children[parent].push_back({i + 1, entry.title});
    parents[entry.depth] = i + 1;
    levels = std::max(levels, entry.depth + 1);
  }
  outline_tree_ = TreeView({.row_height = 30, .indent = std::min(16.0F, 120.0F / levels),
                            .multi_select = false, .overscan = 0, .name = "PDF outline"});
  outline_tree_.set_roots(std::move(children.front()));
  for (std::size_t i = 1; i < children.size(); ++i) {
    if (children[i].empty()) continue;
    outline_tree_.set_children(i, std::move(children[i]));
    outline_tree_.expand(i);
  }
  if (!entries.empty()) outline_tree_.select(1);
  outline_tree_.on_event([this](const TreeViewEvent& e) {
    const bool click = clicking_ && e.kind == TreeViewEventKind::selection_changed;
    if (!click && e.kind != TreeViewEventKind::activated) return;
    const auto items = reader.bookmarks();
    if (!e.item || e.item > items.size() || reader.status().generation != generation_) return;
    if (auto page = items[e.item - 1].page) reader.go_to(*page);
    else if (outline_tree_.expanded(e.item)) outline_tree_.collapse(e.item);
    else outline_tree_.expand(e.item);
  });
}

void Scene::install_outline(WidgetTreeBuilder& builder, const ViewContext& cx) {
  const auto [w, h] = cx.viewport_size;
  outline_box_ = {{w - 239, 78}, {219, h - 130}};
  const auto x = outline_box_.origin.x;
  const auto items = reader.bookmarks();
  const auto status = reader.status().outline;
  // A same-document refresh can replace every bookmark without changing
  // generation. Drop all old item IDs while the new outline is in flight.
  if (focus_outline_ || items.empty() != (outline_tree_.row_count() == 0)) populate_outline();
  outline_tree_.layout({{x + 8, 126}, {203, h - 226}}, cx.scale);
  outline_tree_.append_elements(builder, builder.root());
  if (status.phase == cgpui::pdf::OutlinePhase::loading) outline_label_ = "Loading outline…";
  else if (!status.error.empty()) outline_label_ = status.error;
  else if (items.empty()) outline_label_ = "No bookmarks";
  else {
    const auto index = std::clamp<std::size_t>(outline_tree_.focused_item().value_or(1), 1, items.size());
    const auto page = items[index - 1].page;
    outline_label_ = std::to_string(index) + " / " + std::to_string(items.size()) +
                     (page ? "    Page " + std::to_string(*page + 1) : "    No page target");
  }
  builder.add(builder.root(), WidgetNode{.role = AccessibilityRole::label,
      .name = "PDF outline status", .value = outline_label_, .bounds = {{x + 14, h - 85}, {191, 22}}});
}

void Scene::paint_outline(PaintList& list) const {
  const auto& t = theme_;
  const auto [origin, size] = outline_box_;
  list.fill_stroked_rounded_rect(outline_box_, t.surface, BorderRadii::all(12), t.border, 1);
  list.fill_text({{origin.x + 14, 91}, {138, 24}}, t.text, "Bookmarks", t.font, 17);
  list.fill_text({{origin.x + 174, 94}, {36, 20}}, t.text_muted, "Esc", t.font, 13);
  outline_tree_.paint(list, t);
  const Rect footer{{origin.x + 14, origin.y + size.height - 33}, {191, 22}};
  list.push_clip(footer);
  list.fill_text({footer.origin, {640, 22}}, t.text_muted, outline_label_, t.font, 13);
  list.pop_clip();
}

bool Scene::outline_input(const PlatformEvent& event, const ViewContext& cx) {
  if (!ready || blurred_ || searching_ || cx.input_state().pointer_captured ||
      cx.viewport_size.width < 320 || cx.viewport_size.height < 320) return false;
  const auto* key = std::get_if<KeyboardKey>(&event);
  if (key && key->action == KeyAction::pressed && !key->modifiers.alt &&
      !key->modifiers.control && !key->modifiers.super && cx.input_state().keyboard_focus_element_owner &&
      (key->key_code == 'B' || (outlining_ && key->key_code == 27))) {
    if (key->repeated) return true;
    if (outlining_) close_outline();
    else if (generation_ == reader.status().generation && reader.request_outline())
      outlining_ = focus_outline_ = true;
    return true;
  }
  if (!outlining_ || generation_ != reader.status().generation) return false;
  if (const auto* wheel = std::get_if<PointerScrolled>(&event);
      wheel && !std::isfinite(wheel->delta.y)) return false;
  const auto* button = std::get_if<PointerButton>(&event);
  clicking_ = button && button->pressed && button->button == MouseButton::left;
  const auto consumed = outline_tree_.handle_event(event, cx).consumed;
  clicking_ = false;
  // In narrow windows the panel overlays the page. Header, footer and
  // empty rows must not pass clicks or scroll through to the document.
  if (button && contains(outline_box_, button->position)) return true;
  if (const auto* wheel = std::get_if<PointerScrolled>(&event))
    return contains(outline_box_, wheel->position);
  return consumed;
}

} // namespace lab::pdf
