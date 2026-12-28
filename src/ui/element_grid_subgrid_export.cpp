#include "element_grid_content_baseline_internal.hpp"
#include "element_grid_subgrid_internal.hpp"

namespace cgpui::grid_detail {

void constrain_shared_axes(const ParentTracks& parent, LayoutConstraints& limits, Size area) {
  if (!parent.owner) return;
  const auto& t = parent.owner->grid_template();
  const bool horizontal = t.writing_mode == GridWritingMode::horizontal_tb;
  if (t.shares_axis(horizontal)) limits.min_size.width = limits.max_size.width = area.width;
  if (t.shares_axis(!horizontal)) limits.min_size.height = limits.max_size.height = area.height;
}

// Cache the lines with the layout that produced them. If a height
// measurement becomes final, its descendants must not be laid out a
// second time merely to retrieve their baselines.
Size layout_bound_item(Item& item, ParentTracks& parent, LayoutInput input) {
  if (parent.owner) {
    const auto& t = parent.owner->grid_template();
    if (t.shares_axis(true) || t.shares_axis(false)) {
      item.shared = std::make_unique<SharedLines>();
      parent.shared = item.shared.get();
    }
  }
  return item.element->layout(input).size;
}

// Grid 2 §§9, 11 and 11.6: a group in a shared track belongs to the
// parent too. An unaligned descendant, even one with a natural baseline,
// cannot promote its wrapper ahead of the parent's grid-order fallback.
void Layout::export_groups(const ParentTracks& parent) const {
  for (bool columns : {false, true}) {
    const auto& axis = columns ? spec_.columns : spec_.rows;
    if (!axis.inherited) continue;
    const bool width = columns == horizontal_;
    const auto& context = *baseline_root_[width];
    const auto& participants = context.shifts_[width];
    if (participants.empty()) continue;
    const bool reverse = shared_axis(parent, columns).reverse;
    for (const auto& item : plan_.items) {
      const auto range = columns ? item.columns : item.rows;
      const float origin = columns ? item.flow_inline_origin : item.flow_block_origin;
      for (bool last : {false, true}) {
        if (last ? range.end() != axis.count() : range.start != 0) continue;
        auto& out = parent.shared->edge[width][last != reverse];
        // A nested subgrid already reports in this grid's logical order.
        if (item.shared) {
          const auto& line = item.shared->edge[width][last];
          if (line.priority < out.priority) out = {line.priority, origin + line.offset};
        }
        if (!participants.contains(item.element)) continue;
        const bool end = baseline_alignment(t_, *item.element, columns) == GridAlign::last_baseline;
        if (end != last && range.span != 1) continue;
        const int rank = end == last ? 0 : 1;
        if (rank >= out.priority) continue;
        const auto bounds = item.element->layout_bounds();
        if (!bounds) continue;
        const auto* e = unwrap(item.element);
        const bool use_last = end != reversed_baseline(t_, *item.element, columns);
        const auto b = context.item_baseline(e, bounds->size, use_last, width);
        out = {rank, origin + (b ? *b : context.synthesize_baseline(e, bounds->size, width))};
      }
    }
  }
}

} // namespace cgpui::grid_detail
