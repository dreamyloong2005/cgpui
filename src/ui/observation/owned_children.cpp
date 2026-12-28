#include "collector_internal.hpp"

#include "cgpui/ui/element_animation.hpp"
#include "cgpui/ui/element_button_nodes.hpp"
#include "cgpui/ui/element_choice_nodes.hpp"
#include "cgpui/ui/element_focus_nodes.hpp"
#include "cgpui/ui/element_item_nodes.hpp"
#include "cgpui/ui/element_layout_nodes.hpp"
#include "cgpui/ui/element_pointer_nodes.hpp"
#include "cgpui/ui/element_scroll_nodes.hpp"
#include "cgpui/ui/element_style_nodes.hpp"
#include "cgpui/ui/element_window_control_nodes.hpp"

namespace cgpui::detail {

// The routing tree does not assign ids to children owned by a container.
// Inspect them without registering synthetic focus or accessibility targets.
bool NodeCollector::owned_children(const Element& element, std::size_t parent, std::size_t depth) {
  const auto visit = [&](const Element* child) {
    return !child || dynamic_node(*child, nullptr, parent, depth);
  };
  const auto many = [&](const auto& children) {
    for (const auto& child : children) {
      if (!visit(child.get())) return false;
    }
    return true;
  };
  if (auto* e = dynamic_cast<const StyledElement*>(&element)) return many(e->children());
  if (auto* e = dynamic_cast<const FlexElement*>(&element)) {
    if ((!flexes_ && !grids_) || !e->css_style()) return many(e->children());
    // Keep the ordinary node tree, but a collapsed subtree has no placed
    // flex lines. Its absence is not a sampling failure.
    for (const auto& child : e->children()) {
      auto* flex = flexes_;
      auto* grid = grids_;
      if (child->flex_item().collapsed) {
        flexes_ = nullptr;
        grids_ = nullptr;
      }
      const bool ok = visit(child.get());
      flexes_ = flex;
      grids_ = grid;
      if (!ok) return false;
    }
    return true;
  }
  if (auto* e = dynamic_cast<const VerticalStackElement*>(&element)) return many(e->children());
  if (auto* e = dynamic_cast<const ScrollableListElement*>(&element)) return visit(&e->content());
  if (auto* e = dynamic_cast<const ScrollElement*>(&element)) return visit(e->child());
  if (auto* e = dynamic_cast<const ButtonElement*>(&element)) return visit(e->child());
  if (auto* e = dynamic_cast<const AnimationElement*>(&element)) return visit(e->child());
  if (auto* e = dynamic_cast<const ToggleControlElement*>(&element)) return visit(e->child());
  if (auto* e = dynamic_cast<const ItemElement*>(&element)) return visit(e->child());
  if (auto* e = dynamic_cast<const FocusableElement*>(&element)) return visit(e->child());
  if (auto* e = dynamic_cast<const KeyElement*>(&element)) return visit(e->child());
  if (auto* e = dynamic_cast<const ClickElement*>(&element)) return visit(e->child());
  if (auto* e = dynamic_cast<const PointerElement*>(&element)) return visit(e->child());
  if (auto* e = dynamic_cast<const WindowControlAreaElement*>(&element)) return visit(e->child());
  return true;
}

} // namespace cgpui::detail
