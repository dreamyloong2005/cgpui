#include "element_grid_layout_internal.hpp"
#include "element_grid_observer_internal.hpp"
#include "element_grid_cross_basis_internal.hpp"
#include "element_grid_feedback_internal.hpp"
#include "cgpui/ui/element_layout_nodes.hpp"
#include "element_grid_ratio_internal.hpp"
#include "element_grid_transfer_minimum_internal.hpp"
#include "element_grid_wrapper_breaks_internal.hpp"
#include <algorithm>
#include <optional>
#include <utility>

namespace cgpui {

GridElement::GridElement(GridTemplate tracks, StyleState style, std::vector<AnyElement> children)
    : StyledElement(std::move(style), std::move(children)), tracks_(std::move(tracks)) {}

const GridTemplate& GridElement::grid_template() const { return tracks_; }

void GridElement::set_grid_template(GridTemplate tracks) {
  tracks_ = std::move(tracks);
  for (auto& value : block_baselines_) value.reset();
}

LayoutOutput GridElement::layout(LayoutInput input) const {
  Style box = grid_detail::container_style(*this, input);
  const Style inherited = child_text_style();
  for (const auto& child : children()) if (child) child->inherit_text_style(inherited);
  grid_detail::Layout layout(*this, input, std::move(box));
  if (input.parent_tracks && input.parent_tracks->wrappers)
    if (auto* entry = input.parent_tracks->wrappers->find(*this)) return entry->capture(layout.snapshot());
  if (input.parent_tracks && input.parent_tracks->owner == this && input.parent_tracks->snapshot) {
    auto& capture = *input.parent_tracks->snapshot;
    capture = layout.snapshot();
    return capture.box;
  }
  std::optional<grid_detail::PlacementScope> placement;
  if (input.grid_observer || input.flex_observer) placement.emplace(*this, input);
  return layout.run(input.grid_observer);
}

namespace grid_detail {

Layout::Layout(const GridElement& root, LayoutInput input, Style style)
    : root_(root), t_(root.grid_template()), input_(input),
      style_(std::move(style)),
      spec_(expand(t_, style_, input.constraints,
                   input.parent_tracks && input.parent_tracks->owner == &root
                       ? input.parent_tracks : nullptr)),
      plan_(place_items(spec_, root.children())),
      columns_(spec_.columns, plan_, true), rows_(spec_.rows, plan_, false),
      horizontal_(t_.writing_mode == GridWritingMode::horizontal_tb),
      probes_(input.parent_tracks && input.parent_tracks->parent_layout
              ? &input.parent_tracks->parent_layout->probes_ : nullptr) {
  if (columns_.inherited && input.parent_tracks->parent_layout)
    baseline_root_[horizontal_] = input.parent_tracks->parent_layout->baseline_root_[horizontal_];
  if (rows_.inherited && input.parent_tracks->parent_layout)
    baseline_root_[!horizontal_] = input.parent_tracks->parent_layout->baseline_root_[!horizontal_];
}

void Layout::measure(bool width, bool feedback) {
  const bool columns = horizontal_ == width;
  Axis& axis = columns ? columns_ : rows_;
  const bool needs = axis.needs_measurement();
  if (!needs && !needs_baselines(width)) return;

  const bool first = t_.automatic_minimum ? columns : width;
  CrossBasis cross(columns ? rows_ : columns_, columns ? spec_.rows : spec_.columns,
                   !first || t_.automatic_minimum, !first || feedback);
  LayoutInput probe = input_;
  std::vector<Contribution> contributions;
  contributions.reserve(plan_.items.size());
  for (auto& item : plan_.items) {
    const auto room = cross.area(columns ? item.rows : item.columns);
    const auto height = width ? room : std::nullopt;
    const float basis = columns ? 0 : room.value_or(0);
    resolve_item_edges(*item.element, basis, t_.automatic_minimum);
    auto parent = parent_for(item);
    probe.parent_tracks = &parent;
    probe.constraints = {};
    bool stretch = false;
    const auto vertical = vertical_minimum(*item.element, input_.scale);
    const bool relay = height && relays_height(t_, *item.element, input_.scale);
    if (height && (vertical || relay || (parent.owner && depends_on_ratio(*item.element))))
      probe.constraints.max_size.height = *height;
    bool stretch_y = height && ratio_probe(probe.constraints, t_, *item.element, *height);
    if (relay && stretches(alignment(t_, *item.element, !horizontal_), item.element, false)) {
      stretch_y = true;
      probe.constraints.min_size.height = *height;
    }
    if (!width && room) {
      probe.constraints.max_size.width = *room;
      stretch = stretches(probe_alignment(t_, *item.element, horizontal_, rows_.inherited), item.element, true);
      if (stretch) probe.constraints.min_size.width = *room;
    }
    Size fit_max{};
    if (t_.automatic_minimum)
      fit_css_item(probe, *item.element, stretch, stretch_y, {}, &fit_max, &parent);
    if (parent.owner && subgrid_contributions(width, probe, contributions, first && !feedback && t_.automatic_minimum)) continue;
    float nested_min = -1;
    item.reusable_height = !width && !first;
    if (!(parent.owner && probes_.measure(t_, item, probe, width, basis, nested_min)) &&
        !(width && t_.automatic_minimum &&
          block_width(*item.element, probe, nested_min, item.measured.width))) {
      item.measured = layout_bound_item(item, parent, probe);
    }
    // A block can reach its final height via min-height during an
    // indefinite probe. Its descendants still need the definite Grid
    // allocation for percentages; matching the outer box isn't enough.
    if (item.reusable_height && !parent.owner && t_.automatic_minimum &&
        probe.constraints.min_size.height != probe.constraints.max_size.height) {
      if (const auto* block = dynamic_cast<const StyledElement*>(unwrap(item.element)))
        item.reusable_height = block->children().empty();
      else if (const auto* flex = dynamic_cast<const FlexElement*>(unwrap(item.element)))
        item.reusable_height = !flex->css_style() || flex->children().empty();
    }
    const auto range = columns ? item.columns : item.rows;
    const float max = width ? item.measured.width : item.measured.height;
    const float min = nested_min >= 0 ? nested_min :
        vertical ? (width ? max : std::clamp(*vertical, 0.0F, max)) :
        width ? minimum_width(item.element, max, input_.scale) : max;
    auto& c = contributions.emplace_back(Contribution{range, min, max});
    if (t_.automatic_minimum) cap_transfer_minimum(c, *item.element, width, fit_max, parent);
    if (columns && rows_.inherited) shared_ratio_minimum(t_, *item.element, c);
    record_baseline(c, *item.element, width);
  }
  align_baselines(contributions, width);
  if (needs) axis.measure(std::move(contributions));
}

LayoutOutput Layout::run(LayoutObserver* observer) {
  if (!run_lane_element(false)) {
    resolve_intrinsic_repeats();
    const auto* parent = std::exchange(input_.parent_tracks, nullptr);
    size_tracks();
    resolve_baselines();
    root_.set_layout_bounds({.size = box_.outer});
    for (auto& item : plan_.items) finish(item);
    if (parent && parent->owner == &root_ && parent->shared) export_groups(*parent);
    for (bool last : {false, true}) root_.block_baselines_[last] = container_baseline(last);
    position_out_of_flow();
  }
  if (observer) observer->record(root_, {box_.content_offset, box_.content},
      {columns_, horizontal_, t_.axis_reversed(true), plan_.before_columns, spec_.columns.count()},
      {rows_, !horizontal_, t_.axis_reversed(false), plan_.before_rows, spec_.rows.count()});
  return {.size = box_.outer};
}
} // namespace grid_detail
} // namespace cgpui
