#pragma once

#include "cgpui/ui/element_grid.hpp"

namespace cgpui::grid_detail {

// Lightweight alignment view, not a copy of the full placement/track lists.
struct SubjectStyle {
  std::optional<GridWritingMode> writing_mode;
  std::optional<GridTextOrientation> text_orientation;
  std::optional<bool> rtl;
  GridContentBaseline content_baseline;
  SubjectStyle(const GridPlacement& placement);
  SubjectStyle(const Element& element);
 private:
  void merge_flex(const Element* element);
};

[[nodiscard]] GridPlacement lane_placement(const Element& child);

} // namespace cgpui::grid_detail
