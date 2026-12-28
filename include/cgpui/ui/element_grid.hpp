#pragma once

#include "cgpui/ui/element_style_nodes.hpp"
#include "cgpui/ui/grid_css.hpp"
#include "cgpui/ui/grid_display.hpp"
#include "cgpui/ui/grid_layout.hpp"
#include "cgpui/ui/grid_positioning_host.hpp"

#include <optional>

namespace cgpui {

namespace grid_detail { class Layout; }

// Reuse styled-box painting, clipping, ordering and subtree translation.
class GridElement final : public StyledElement, public GridPositioningHost {
 public:
  explicit GridElement(GridTemplate tracks, StyleState style = {},
                       std::vector<AnyElement> children = {});
  [[nodiscard]] LayoutOutput layout(LayoutInput input) const override;
  [[nodiscard]] GridLayout layout_grid(LayoutInput input, GridLayoutHost host = GridLayoutHost::normal) const;
  [[nodiscard]] const GridTemplate& grid_template() const;
  // Replace tracks for the next layout without discarding child state.
  void set_grid_template(GridTemplate tracks);
  // A static nested Grid may have a positioned Grid parent. Direct
  // absolute children then resolve lines in that parent, not locally.
  void set_static_grid_item(bool enabled);
  [[nodiscard]] std::optional<Point> grid_static_position(const Element& child) const override;
  // Physical offset from the laid-out margin box's top (left in vertical
  // writing). Without an in-flow item the caller synthesizes a baseline
  // according to its own formatting context.
  [[nodiscard]] std::optional<float> block_baseline(bool last = false) const;

 private:
  friend class grid_detail::Layout;
  GridTemplate tracks_;
  bool static_grid_item_ = false;
  // Physical offsets relative to the last laid-out margin box.
  mutable std::optional<float> block_baselines_[2];
};

} // namespace cgpui
