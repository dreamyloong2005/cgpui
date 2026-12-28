#include "element_grid_layout_internal.hpp"
#include "element_grid_content_baseline_internal.hpp"
#include "element_grid_baseline_group_internal.hpp"
#include "element_grid_baseline_gaps_internal.hpp"

#include <algorithm>

namespace cgpui::grid_detail {

bool Layout::needs_baselines(bool width) const {
  if (baseline_root_[width] != this) return false;
  return std::ranges::any_of(plan_.items, [&](const Item& i) {
    const auto a = baseline_alignment(t_, *i.element, width == horizontal_);
    if (a == GridAlign::baseline || a == GridAlign::last_baseline) return true;
    const auto* grid = dynamic_cast<const GridElement*>(unwrap(i.element));
    if (!grid) return false;
    const auto& t = grid->grid_template();
    return t.shares_axis(width == (t.writing_mode == GridWritingMode::horizontal_tb));
  });
}

// §9 and §12.5: projected subgrid items join their ancestor's group.
// Each shim must affect both the intrinsic contribution and the eventual
// placement. A subgrid reads the same shim when it lays out its own item.
void Layout::align_baselines(std::span<Contribution> items, bool width) {
  auto& saved = dependent_baselines_[width];
  saved.clear();
  classify_baseline_limits(items, width);
  if (std::ranges::any_of(items, [](const auto& c) {
        return c.participant && (c.last_baseline || c.conditional_edge ||
                                 c.synthetic_extent >= 0 || c.baseline_inset || c.baseline_gaps);
      })) {
    for (auto& c : items) {
      if (c.participant) saved.push_back(c);
      if (c.baseline_inset) c.participant = nullptr; // No provisional shim during sizing.
    }
  }
  baseline_groups(items, shifts_[width], nullptr);
}

void Layout::resolve_baselines() {
  for (bool width : {false, true}) {
    auto& saved = dependent_baselines_[width];
    if (saved.empty()) continue;
    const auto& axis = width == horizontal_ ? columns_ : rows_;
    for (auto& c : saved) {
      if (c.baseline_gaps) resolve_baseline_gaps(c, axis);
      resolve_baseline_space(c, width);
    }
    baseline_groups(saved, shifts_[width], &axis);
  }
}

std::optional<float> Layout::baseline_shift(const Element* element, bool width) const {
  const auto& shifts = baseline_root_[width]->shifts_[width];
  const auto found = shifts.find(element);
  if (found == shifts.end()) return {};
  return found->second;
}

} // namespace cgpui::grid_detail
