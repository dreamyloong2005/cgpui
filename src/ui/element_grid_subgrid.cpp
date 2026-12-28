#include "element_grid_layout_internal.hpp"
#include "element_grid_baseline_gaps_internal.hpp"
#include "element_grid_feedback_internal.hpp"
#include "element_grid_cross_basis_internal.hpp"
#include "element_grid_subgrid_internal.hpp"
#include "element_grid_ratio_internal.hpp"
#include "element_grid_transfer_minimum_internal.hpp"
#include <algorithm>

namespace cgpui::grid_detail {

// On a shared axis descendants contribute individually to the parent
// tracks; measuring the entire child as a single spanning box loses the
// distinction between a wide first track and a wide second track.
bool Layout::subgrid_contributions(bool width,
                                   LayoutInput probe, std::vector<Contribution>& out, bool estimate,
                                   const GapProjection* outer) {
  const auto& child = *probe.parent_tracks->owner;
  const auto& t = child.grid_template();
  const bool columns = width == (t.writing_mode == GridWritingMode::horizontal_tb);
  if (!t.shares_axis(columns)) return false;
  const auto from = shared_axis(*probe.parent_tracks, columns);
  const auto inherited = child.child_text_style();
  for (const auto& node : child.children()) if (node) node->inherit_text_style(inherited);
  auto box = container_style(child, probe);
  Layout nested(child, probe, std::move(box));
  Axis& x = nested.horizontal_ ? nested.columns_ : nested.rows_;
  Axis& y = nested.horizontal_ ? nested.rows_ : nested.columns_;
  // §12.1: projection follows the ancestor's pass even when a rotated
  // subgrid names this shared axis "rows". Do not size the standalone
  // axis early: grandchildren see definite maxima or infinite space.
  estimate = estimate && !t.lanes && !probe.parent_tracks->projection;
  const bool fitted = nested.fit_projection(width, estimate);
  const CrossBasis heights(y, nested.horizontal_ ? nested.spec_.rows : nested.spec_.columns,
                            width && (fitted || t.automatic_minimum), fitted);
  const CrossBasis widths(x, nested.horizontal_ ? nested.spec_.columns : nested.spec_.rows, !width, fitted);
  const auto first = out.size();
  std::vector<Contribution> automatic;
  auto* budget = probe.parent_tracks->projection;
  const bool lanes = t.lanes && t.lanes->display != GridLaneDisplay::unspecified;
  const auto& local = columns ? nested.spec_.columns : nested.spec_.rows;
  const auto [start, end] = edge_insets(nested.style_, width, local.reversed);
  // Intrinsic sizing resolves cyclic gaps against zero (CSS Align §8).
  // Preserve the original expression for final baseline placement.
  const float gap = local.gap_calculation ? positive(local.gap_calculation.resolve(0)) :
                    local.gap_percent ? positive(local.gap_offset) : local.gap;
  const float gutter = (gap - from.tracks.gap) / 2;
  const bool custom = (columns ? t.column_gap || t.column_gap_percent : t.row_gap || t.row_gap_percent) ||
                      local.gap_calculation || nested.style_.gap > 0;
  const GapProjection gaps(outer, from, local, start, end, gutter, custom);
  for (auto& inner : nested.plan_.items) {
    if (budget && budget->exceeded) return true;
    bool any = false;
    if (lanes) {
      // A regular Grid plan has already filled (and possibly clipped)
      // the auto slots. Recover the original unresolved lane span.
      const auto [col, row] = resolve_item(*inner.element, nested.spec_);
      const auto local = columns ? col : row;
      any = !local.definite();
      if (any) (columns ? inner.columns : inner.rows) = Range{0, std::min(local.span, from.range.span)};
    }
    auto& items = any ? automatic : out;
    const auto range = columns ? inner.columns : inner.rows;
    const auto h = heights.area(nested.horizontal_ ? inner.rows : inner.columns);
    const auto w = widths.area(nested.horizontal_ ? inner.columns : inner.rows);
    const float basis = columns ? 0 : (nested.horizontal_ ? w : h).value_or(0);
    resolve_item_edges(*inner.element, basis, t.automatic_minimum);
    auto parent = nested.parent_for(inner);
    parent.projection = budget;
    auto input = probe;
    input.parent_tracks = &parent;
    input.constraints = {};
    bool stretch = false;
    if (w) {
      input.constraints.max_size.width = *w;
      const auto align = probe_alignment(t, *inner.element, nested.horizontal_, nested.rows_.inherited);
      stretch = stretches(align, inner.element, true);
      if (stretch) input.constraints.min_size.width = *w;
    }
    const auto vertical = vertical_minimum(*inner.element, input.scale);
    bool stretch_y = false;
    if (h) {
      if (vertical || parent.owner || relays_height(t, *inner.element, input.scale)) {
        input.constraints.max_size.height = *h;
        stretch_y = stretches(alignment(t, *inner.element, !nested.horizontal_), inner.element, false);
        if (stretch_y) input.constraints.min_size.height = *h;
      }
      stretch_y |= ratio_probe(input.constraints, t, *inner.element, *h);
    }
    Size fit_max{};
    if (t.automatic_minimum)
      nested.fit_css_item(input, *inner.element, stretch, stretch_y, {}, &fit_max, &parent);
    const auto begin = items.size();
    if (parent.owner && subgrid_contributions(width, input, items, estimate, &gaps)) {
      // Preserve the local offset (already mirrored by project_items)
      // until the whole automatic wrapper has been slid across its slots.
      if (any)
        for (auto i = begin; i < items.size(); ++i) items[i].candidate_span = range.span;
      continue;
    }
    float max;
    float nested_min = -1;
    if (parent.owner && nested.probes_.measure(t, inner, input, width, basis, nested_min)) {
      max = width ? inner.measured.width : inner.measured.height;
    } else if (!(width && t.automatic_minimum && block_width(*inner.element, input, nested_min, max))) {
      const auto measured = inner.element->layout(input).size;
      max = width ? measured.width : measured.height;
    }
    const float min = nested_min >= 0 ? nested_min :
        vertical ? (width ? max : std::clamp(*vertical, 0.F, max)) :
        width ? minimum_width(inner.element, max, input.scale) : max;
    items.push_back({range, min, max});
    if (t.automatic_minimum) cap_transfer_minimum(items.back(), *inner.element, width, fit_max, parent);
    nested.record_baseline(items.back(), *inner.element, width);
    if (items.back().participant && !budget && !lanes) items.back().baseline_gaps = gaps.capture();
  }
  if (!automatic.empty())
    project_automatic_lanes(budget, automatic, out, from.range.span, start, end, gutter);
  if (budget && budget->exceeded) return true;
  project_items(out, first, from, start, end, gutter);
  if (!outer) finish_projection(std::span(out).subspan(first));
  return true;
}

} // namespace cgpui::grid_detail
