#include "element_grid_layout_internal.hpp"
#include "element_grid_lane_overflow_internal.hpp"
#include "element_grid_overflow_path_internal.hpp"
#include "element_grid_overflow_policy_internal.hpp"
#include "paint_clip_transform.hpp"

#include <algorithm>

namespace cgpui::grid_detail {
namespace {

// Logical offsets already include content alignment, collapsed tracks and
// gutters. Even an empty explicit track contributes to scrollable overflow.
float track_end(const Axis& axis, float shared_inset) {
  double end = 0;
  for (std::size_t i = 0; i < axis.sizes.size(); ++i)
    end = std::max(end, axis.offsets[i] + axis.sizes[i]);
  // §9: shared tracks already account for the trailing subgrid inset.
  return static_cast<float>(end) - (axis.inherited ? shared_inset : 0);
}

struct Reach {
  float start, extent, end_padding;
  bool reversed;

  float distance(float origin, float size) const {
    return reversed ? start - origin : origin + size - start;
  }
};

} // namespace

// Position 4 §2: accumulate aligned margin boxes before relative/sticky
// shifts. Neither transformed ink nor descendant overflow changes this CB.
void include_flow_box(Size& extent, Rect box, Rect content, EdgeSizes p, bool rx, bool ry) {
  const float x = box.origin.x - content.origin.x, y = box.origin.y - content.origin.y;
  extent.width = std::max(extent.width, (rx ? content.size.width - x : x + box.size.width) + p.left + p.right);
  extent.height = std::max(extent.height, (ry ? content.size.height - y : y + box.size.height) + p.top + p.bottom);
}

Size Layout::scroll_size(bool in_flow_only) const {
  const auto& p = root_.style().padding;
  const auto [rx, ry] = scroll_origin(t_);
  const float w = box_.content.width + p.left + p.right;
  const float h = box_.content.height + p.top + p.bottom;
  Reach x{box_.content_offset.x - p.left + (rx ? w : 0), w, rx ? p.left : p.right, rx};
  Reach y{box_.content_offset.y - p.top + (ry ? h : 0), h, ry ? p.top : p.bottom, ry};
  const float tw = lane_reach_ ? lane_reach_->width
      : track_end(horizontal_ ? columns_ : rows_, in_flow_only ? x.end_padding : 0);
  const float th = lane_reach_ ? lane_reach_->height
      : track_end(horizontal_ ? rows_ : columns_, in_flow_only ? y.end_padding : 0);
  x.extent = std::max(w, tw + p.left + p.right);
  y.extent = std::max(h, th + p.top + p.bottom);
  if (in_flow_only) return {x.extent, y.extent};

  // CSS Overflow §3.3: preserve end padding after in-flow margin boxes.
  // Positioned and propagated overflow can extend this rectangle, but
  // doesn't itself incur another copy of the container's padding.
  const auto include = [&](auto&& visit, const Element& e, bool direct, AffineTransform parent, OverflowPath path) -> void {
    if (e.position() == Position::fixed || e.grid_placement().external_containing_block) return;
    const auto bounds = e.layout_bounds();
    if (!bounds) return;
    const auto* style = box_style(unwrap(&e));
    const auto transform = style ? compose(parent, style->transform) : parent;
    const auto& [origin, size] = *bounds;
    const EdgeSizes margin = style ? style->margin : EdgeSizes{};
    const float width = size.width - margin.left - margin.right;
    const float height = size.height - margin.top - margin.bottom;
    if (width > 0 && height > 0) {
      if (path.flow.x) x.extent = std::max(x.extent, x.distance(origin.x + margin.left, width));
      if (path.flow.y) y.extent = std::max(y.extent, y.distance(origin.y + margin.top, height));
      // CSS Transforms §3: transformations may extend but never shrink
      // overflow. Project the same border box and nested matrices as paint.
      if (transform != AffineTransform::identity()) {
        const Rect box{{origin.x + margin.left, origin.y + margin.top}, {width, height}};
        const auto projected = transform_clip_rect_to_framebuffer_aabb(box, transform);
        if (path.flow.x) x.extent = std::max(x.extent, x.distance(projected.origin.x, projected.size.width));
        if (path.flow.y) y.extent = std::max(y.extent, y.distance(projected.origin.y, projected.size.height));
      }
    }
    if (direct && e.position() == Position::relative) {
      x.extent = std::max(x.extent, x.distance(origin.x, size.width) + x.end_padding);
      y.extent = std::max(y.extent, y.distance(origin.y, size.height) + y.end_padding);
    }
    if (const auto* nested = dynamic_cast<const GridElement*>(unwrap(&e));
        nested && nested->grid_template().containment.paint) return;
    if (const auto* group = dynamic_cast<const StyledElement*>(unwrap(&e))) {
      const auto axes = overflow_axes(e, style);
      for (const auto& child : group->children()) if (child) {
        const auto next = path.descend(*group, *child, axes);
        if (next.flow.x || next.flow.y || next.containing.x || next.containing.y)
          visit(visit, *child, false, transform, next);
      }
    }
  };
  for (const auto& child : root_.children()) if (child) include(include, *child, true, {}, {});
  return {x.extent, y.extent};
}
} // namespace cgpui::grid_detail
