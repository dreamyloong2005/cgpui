#include "element_flex_css_internal.hpp"
#include "element_grid_layout_internal.hpp"
#include "cgpui/ui/element_image_nodes.hpp"

#include <algorithm>
#include <cmath>

namespace cgpui::flex_detail {

void transfer_ratio(const Item& item, Axis main, std::optional<float> fixed, float inline_basis,
                    float& minimum, float& content) {
  const auto* e = grid_detail::unwrap(item.node);
  const auto& m = item.main;
  const auto& c = item.cross;
  if (item.ratio > 0) {
    const auto* image = dynamic_cast<const ImageElement*>(e);
    const auto transfer = [&](float cross) {
      return item.ratio_border_box ? std::max(0.f, (cross + c.inset) * item.ratio - m.inset)
                                   : cross * item.ratio;
    };
    const float low = transfer(c.low), high = transfer(c.high);
    if (image) {
      const auto& source = image->source();
      const auto& asset = image->asset();
      // The natural inline size is the scale; an authored ratio can
      // change the intrinsic block size, including in vertical writing.
      Axis axis = main;
      if (!main.inline_axis) axis.horizontal = !axis.horizontal;
      const float native = source.intrinsic_size() ? extent(source.intrinsic_size()->object_size(), axis)
          : extent(asset.logical_size, axis) > 0 ? extent(asset.logical_size, axis)
          : static_cast<float>(axis.horizontal ? asset.pixel_width : asset.pixel_height);
      content = minimum = std::clamp(main.inline_axis ? native : transfer(native), low, high);
    }
    minimum = std::clamp(minimum, low, high);
    if (fixed) {
      content = transfer(*fixed);
      minimum = image ? content : std::max(minimum, content);
    }
  }
  if (item.props.containment.contains_size(main.inline_axis)) content = minimum = 0;
  if (item.props.svg_ratio_only && item.ratio > 0 && !fixed) {
    // CSS Sizing §5.2.2: stretch the margin box in the inline axis,
    // then transfer only its content box through the intrinsic ratio.
    const auto& line = main.inline_axis ? m : c;
    const float inline_limit = std::isfinite(inline_basis)
        ? std::max(0.f, inline_basis - line.margin.sum() - line.inset) : 300.f;
    content = std::clamp(main.inline_axis ? inline_limit : inline_limit * item.ratio,
                         c.low * item.ratio, c.high * item.ratio);
    minimum = 0;
  }
}

} // namespace cgpui::flex_detail
