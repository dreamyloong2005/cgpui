#include "element_grid_layout_internal.hpp"
#include "element_grid_fragment_sources_internal.hpp"
#include "element_grid_fragment_absolute_internal.hpp"
#include "element_grid_break_propagation_internal.hpp"

#include <algorithm>
#include <utility>

namespace cgpui {

GridLayout GridElement::layout_grid(LayoutInput input, GridLayoutHost host) const {
  return grid_detail::Layout::snapshot_root(*this, input, host);
}

GridLayout grid_detail::Layout::snapshot_root(const GridElement& root, LayoutInput input,
                                             GridLayoutHost host, FragmentSources* sources) {
  auto style = container_style(root, input);
  const auto inherited = root.child_text_style();
  for (const auto& child : root.children()) {
    if (child) child->inherit_text_style(inherited);
  }
  Layout layout(root, input, std::move(style));
  layout.flow_ = sources;
  return layout.snapshot(host);
}

namespace grid_detail {
namespace {

GridUsedTracks used(Axis& axis, const AxisSpec& spec, int before) {
  // Keep area-generated line names for placement but not CSSOM.
  for (std::size_t n = 0; n < spec.explicit_name_counts.size(); ++n)
    axis.names[n + before].resize(spec.explicit_name_counts[n]);
  for (std::size_t n = 0; n < spec.inherited_name_counts.size(); ++n) {
    auto& names = axis.names[n + before];
    names.erase(names.begin(), names.begin() + spec.inherited_name_counts[n]);
  }
  GridUsedTracks result{std::move(axis.sizes), axis.snapshot_offsets(), std::move(axis.names),
                        before, spec.count(), spec.inherited};
  result.stacking = axis.stacking;
  if (spec.inherited) result.shared.emplace(std::move(axis.inherited_sizes), spec.names, axis.gap);
  return result;
}

} // namespace

GridLayout Layout::snapshot(GridLayoutHost host) {
  GridLayout result;
  host_ = host;
  result.container_breaks = root_.grid_placement().breaks;
  const auto* binding = input_.parent_tracks;
  if (binding && binding->owner == &root_ && binding->snapshot && binding->parent_layout) {
    if (auto* outer = binding->parent_layout->flow_) {
      flow_ = &outer->nested[&root_];
      result.container_breaks.inherit_lines(outer->layout.container_breaks);
      flow_->host = outer->host;
      flow_->columns = outer->columns != (horizontal_ != binding->parent_layout->horizontal_);
    }
  }
  result.writing_mode = t_.writing_mode;
  if (flow_) flow_->layout.container_breaks = result.container_breaks;
  capture_ = &result;
  result.box = run(input_.grid_observer);
  capture_ = nullptr;
  result.content = {box_.content_offset, box_.content};
  result.scroll_size = scroll_size();
  result.columns = used(columns_, spec_.columns, plan_.before_columns);
  result.rows = used(rows_, spec_.rows, plan_.before_rows);
  result.rtl = t_.used_rtl();
  // The lanes layout has a separate final placement pass.
  if (result.columns.stacking || result.rows.stacking)
    for (const auto& item : plan_.items) capture_breaks(result, item);
  // Contain §3.1: full size containment (not inline-size alone) suppresses
  // all descendant requests before publishing or propagating this snapshot.
  result.monolithic = t_.containment.contains_size(false);
  if (result.monolithic) result.item_breaks.clear();
  else contain_breaks(result, t_.containment);
  result.row_breaks = result.break_points(GridFragmentainer::page);
  if (flow_) {
    // Preserve the resolved sizing functions, not the original syntax.
    // In particular a percentage minimum may have resolved to a fixed size.
    auto& axis = flow_->columns ? columns_ : rows_;
    const bool width = flow_->columns == horizontal_;
    const float used = width ? box_.content.width : box_.content.height;
    const auto max = stack_box_content_rect({.size=style_.max_size}, style_).size;
    const auto& zero = root_.grid_placement().zeros;
    const bool fixed = width ? style_.preferred_size.width > 0 || zero.width
                             : style_.preferred_size.height > 0 || zero.height;
    flow_->limit = fixed ? used : std::max(used, width ? max.width : max.height);
    for (const auto& s : axis.sizing) {
      const bool expandable = !axis.definite &&
          (s.maximum == GridTrack::Kind::fraction || s.maximum == GridTrack::Kind::automatic);
      flow_->growable.push_back(!axis.inherited && !s.collapsed &&
          (s.minimum != GridTrack::Kind::pixels || expandable));
    }
    capture_anchors(root_, *flow_, spec_, axis, flow_->columns ? plan_.before_columns : plan_.before_rows);
    flow_->offsets = std::move(axis.offsets);
  }
  return result;
}

} // namespace grid_detail
} // namespace cgpui
