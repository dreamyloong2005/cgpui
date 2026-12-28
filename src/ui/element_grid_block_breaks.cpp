#include "element_grid_block_breaks_internal.hpp"
#include "element_grid_wrapper_breaks_internal.hpp"

#include <typeinfo>

namespace cgpui::grid_detail {
namespace {

const Element* edge(const Element& element, bool before) {
  const auto* stack = break_stack(element);
  if (!stack) return nullptr;
  const auto& children = stack->children();
  for (std::size_t i = 0; i < children.size(); ++i) {
    const auto& child = children[before ? i : children.size() - i - 1];
    if (child && child->position() == Position::relative)
      return child->flex_item().inline_block ? nullptr : child.get();
  }
  return nullptr;
}

} // namespace

const StyledElement* break_stack(const Element& element) {
  if (typeid(element) != typeid(StyledElement) || element.flex_item().containment.contains_size(false))
    return nullptr;
  const auto& stack = static_cast<const StyledElement&>(element);
  return stack.children().empty() ? nullptr : &stack;
}

// CSS Break §3.1.1: each edge follows its own chain. Preserve requests
// in tree order, including different targets and competing page sides.
void block_edges(GridLayout& layout, const Element& element, GridItemBreaks range, const WrapperBreaks* wrappers) {
  const auto mode = element.grid_placement().writing_mode.value_or(layout.writing_mode);
  const bool parallel = (mode == GridWritingMode::horizontal_tb) ==
                        (layout.writing_mode == GridWritingMode::horizontal_tb);
  range.axis = parallel ? GridBreakAxis::rows : GridBreakAxis::columns;
  for (bool before : {true, false}) {
    for (auto* child = edge(element, before); child; child = edge(*child, before)) {
      const auto& rules = child->grid_placement().breaks;
      const auto value = before ? rules.before : rules.after;
      if (value != GridBreak::automatic) {
        range.rules = {};
        (before ? range.rules.before : range.rules.after) = value;
        layout.item_breaks.push_back(range);
      }
      if (wrappers) wrappers->append(layout, *child, range, before, !before);
    }
  }
}

} // namespace cgpui::grid_detail
