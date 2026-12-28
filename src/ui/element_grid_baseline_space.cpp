#include "element_grid_layout_internal.hpp"
#include "element_grid_baseline_limits_internal.hpp"
#include "cgpui/ui/element_layout_nodes.hpp"
#include <algorithm>

namespace cgpui::grid_detail {

// Spanned areas include distributed space and projected subgrid insets.
void Layout::resolve_baseline_space(Contribution& c, bool width, const Axis* estimate) const {
  const auto& axis = estimate ? *estimate : (width == horizontal_ ? columns_ : rows_);
  if (c.baseline_inset) {
    const auto extent = resolve_baseline_extent(c, axis, width, t_.writing_mode);
    if (!extent) {
      c.participant = nullptr;
      return;
    }
    const auto* e = unwrap(c.participant);
    auto used = e->layout_bounds().value_or(Rect{}).size;
    (width ? used.width : used.height) = *extent;
    // Track or Flex line distribution can change the exported baseline.
    const auto* grid = dynamic_cast<const GridElement*>(e);
    const auto* flex = dynamic_cast<const FlexElement*>(e);
    if (grid || (flex && flex->css_style())) {
      auto probe = input_;
      probe.constraints = {used, used};
      ParentTracks binding{grid, &columns_, &rows_, {}, {}, &spec_, plan_.before_columns, plan_.before_rows, this};
      binding.subject = e;
      if (grid && (grid->grid_template().shares_axis(true) || grid->grid_template().shares_axis(false)))
        if (auto it = std::ranges::find(plan_.items, c.participant, &Item::element); it != plan_.items.end())
          binding = parent_for(*it);
      probe.parent_tracks = &binding;
      used = e->layout(probe).size;
    }
    const auto line = item_baseline(e, used, c.local_last, width);
    const auto baseline = line ? *line : synthesize_baseline(e, used, width);
    const bool far = c.last_baseline != t_.axis_reversed(width == horizontal_);
    c.baseline_extent = (width ? used.width : used.height) + *c.baseline_inset;
    c.baseline_distance += far ? (width ? used.width : used.height) - baseline : baseline;
  } else if (c.synthetic_extent >= 0) {
    const float extent = std::clamp(axis.length(c.range), c.min_content, c.synthetic_extent);
    const auto* e = unwrap(c.participant);
    const auto line = [&](float n) { return synthesize_baseline(e, {n, n}, width); };
    const float delta = line(extent) - line(c.baseline_extent);
    const bool far = c.last_baseline != t_.axis_reversed(width == horizontal_);
    c.baseline_distance += far ? extent - c.baseline_extent - delta : delta;
    c.baseline_extent = extent;
  }
}

// Inactive percentage limits must still contribute the §12.5 shim.
void Layout::classify_baseline_limits(std::span<Contribution> items, bool width) const {
  const auto& axis = width == horizontal_ ? columns_ : rows_;
  std::optional<Axis> probe;
  for (auto& c : items) {
    if (!needs_baseline_limit_probe(c, axis, width)) continue;
    if (!probe) {
      probe = axis;
      probe->measure(std::vector<Contribution>(items.begin(), items.end()));
      const float extent = probe->extent();
      const auto box = resolve_stack_box({extent, extent}, style_, input_.constraints);
      const auto room = (width == horizontal_ ? spec_.columns : spec_.rows).available;
      probe->fit(room.value_or(width ? box.content.width : box.content.height));
    }
    resolve_baseline_space(c, width, &*probe);
    c.baseline_inset.reset();
  }
}

} // namespace cgpui::grid_detail
