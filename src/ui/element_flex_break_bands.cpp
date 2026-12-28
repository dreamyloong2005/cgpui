#include "element_flex_break_bands_internal.hpp"

#include "cgpui/ui/element_layout_nodes.hpp"
#include "element_flex_break_inside_internal.hpp"
#include "element_flex_legacy_internal.hpp"
#include "element_grid_breaks_internal.hpp"

#include <algorithm>
#include <optional>
#include <unordered_map>
#include <utility>

namespace cgpui::flex_detail {

FlexBreak break_rule(GridBreak value, GridFragmentainer host) {
  switch (grid_detail::effective_break(value, host)) {
    case GridBreak::force: return FlexBreak::force;
    case GridBreak::avoid: return FlexBreak::avoid;
    default: return FlexBreak::automatic;
  }
}

// CSS Containment §3.2 traps descendant forces, not breaks authored
// on the containment box itself.
FlexBreak combine_edge(const FlexElement& box, FlexBreak own, FlexBreak edge) {
  return box.flex_item().containment.layout && edge == FlexBreak::force ? own : std::max(own, edge);
}

Result<BreakBands> break_bands(const FlexElement& root, bool horizontal,
                               GridFragmentainer host, SlotReader slots) {
  // §10 defines a row relative to the fragmentainer's block flow, not
  // the nested container's own writing mode. Never re-sort the slots.
  const auto [main, cross] = axes(*root.css_style());
  const bool row = main.horizontal != horizontal;
  const auto children = root.children();
  std::unordered_map<const Element*, std::size_t> source;
  for (std::size_t i = 0; i < children.size(); ++i) {
    const auto& child = children[i];
    if (child->position() == Position::relative && !child->flex_item().collapsed)
      source.emplace(child.get(), i);
  }
  const auto& items = slots(root).items;
  const Error changed{ErrorCode::invalid_argument, "Relayout required after changing Flex items"};
  if (items.size() != source.size()) return std::unexpected(changed);
  BreakBands result;
  std::optional<std::pair<int, std::size_t>> previous;
  for (const auto& item : items) {
    const auto index = source.find(item.node);
    if (index == source.end()) return std::unexpected(changed);
    const auto& child = children[index->second];
    // Same pointers and count do not prove the order survived a move.
    // Check the same stable order as layout, using only the live child.
    auto props = child->flex_item();
    if (root.css_style()->legacy_box) use_legacy_item(props);
    const auto rank = std::pair{props.order, index->second};
    if (previous && rank <= *previous) return std::unexpected(changed);
    previous = rank;
    result.sources.push_back(index->second);
    result.parallel.push_back(false);
    auto& interior = result.interior.emplace_back();
    auto before = break_rule(item.breaks.before, host), after = break_rule(item.breaks.after, host);
    if (const auto* nested = dynamic_cast<const FlexElement*>(child.get()); nested && nested->css_style()) {
      const auto inner = break_bands(*nested, horizontal, host, slots);
      if (!inner) return std::unexpected(inner.error());
      if (!inner->bands.empty()) {
        before = combine_edge(*nested, before, inner->bands.front().before);
        after = combine_edge(*nested, after, inner->bands.back().after);
        result.parallel.back() = independent_flow(*nested, *inner, slots(*nested), row ? cross : main);
        interior = inside_points(*nested, *inner, slots(*nested), row ? cross : main, host);
      }
    }
    if (row && !item.first_on_line) {
      auto& line = result.bands.back();
      line.before = std::max(line.before, before);
      line.after = std::max(line.after, after);
    } else {
      if (!row && item.first_on_line) result.starts.push_back(result.bands.size());
      result.bands.push_back({item.start, item.end, before, after});
    }
  }
  return result;
}

} // namespace cgpui::flex_detail
