#include "element_grid_limits_internal.hpp"
#include "element_grid_ratio_internal.hpp"
#include "element_grid_ratio_fit_internal.hpp"
#include "cgpui/ui/element_image_nodes.hpp"

#include <algorithm>
#include <cmath>
#include <limits>

namespace cgpui::grid_detail {

void constrain_css_item(LayoutConstraints& limits, const Element& element,
                        std::optional<Size> percentage_basis, LayoutConstraints keywords) {
  const Element* e = unwrap(&element);
  std::optional<Style> resolved;
  const Size basis = percentage_basis.value_or(limits.max_size);
  const Style* s = limited_style(element, basis, resolved);
  s = apply_keyword_limits(s, keywords, resolved);
  if (!s) return;
  // Percentages in abspos sizes reference the containing block before insets.
  const auto& item = element.grid_placement();
  const auto width = preferred_item_size(item, *s, true, basis.width);
  const auto height = preferred_item_size(item, *s, false, basis.height);
  if (const auto* image = dynamic_cast<const ImageElement*>(e)) {
    const auto ratio = image_ratio(*image, item.aspect_ratio);
    auto natural = image->source().intrinsic_size();
    // Resolve the missing dimension through the preferred ratio before
    // considering a fallback width or height from the default object size.
    if (natural && ratio.width > 0 && ratio.height > 0) natural->ratio = ratio;
    constrain_image(limits, ratio, *s, width, height, natural ? std::optional(natural->object_size()) : std::nullopt);
    return;
  }
  const auto apply = [](float& lower, float& upper, std::optional<float> preferred,
                        float inset, float minimum, float maximum) {
    minimum = std::max(minimum, inset);
    const float cap = std::max(minimum, maximum);
    if (preferred) {
      lower = upper = std::clamp(*preferred + inset, minimum, cap);
    } else {
      lower = std::clamp(lower, minimum, cap);
      upper = std::clamp(upper, lower, cap);
    }
  };
  // Min/max clamping can close a range without fixing the preferred size.
  const RatioAxes definite{width || limits.min_size.width == limits.max_size.width,
                           height || limits.min_size.height == limits.max_size.height};
  const auto p = layout_insets(*e, *s);
  const auto& m = s->margin;
  apply(limits.min_size.width, limits.max_size.width, width,
        p.left + p.right + m.left + m.right, s->min_size.width, s->max_size.width);
  apply(limits.min_size.height, limits.max_size.height, height,
        p.top + p.bottom + m.top + m.bottom, s->min_size.height, s->max_size.height);
  if (auto ratio = item.aspect_ratio) transfer_ratio(limits, *s, p, *ratio, definite);
}

// Grid §6.2 applies both during track measurement and final layout.
bool Layout::fit_css_item(LayoutInput& input, const Element& element, bool stretch_x,
                          bool stretch_y, std::optional<Size> percentage_basis, Size* fit_max, ParentTracks* parent) const {
  auto& upper = input.constraints.max_size;
  const auto available = upper, basis = percentage_basis.value_or(available);
  enum class Fit { none, width, height } fit = Fit::none;
  const auto& p = element.grid_placement();
  if (p.aspect_ratio) fit_normal_ratio(input.constraints, t_, element, basis, stretch_x, stretch_y);
  if (p.aspect_ratio && !stretch_x && !stretch_y && parent && input.parent_tracks == parent) {
    const bool horizontal = SubjectStyle(element).writing_mode.value_or(t_.writing_mode) == GridWritingMode::horizontal_tb;
    if (auto fitted = fit_ratio_item(input, element, basis, horizontal, *parent)) return *fitted;
  }
  if ((!stretch_x && std::isfinite(upper.width)) || (!stretch_y && std::isfinite(upper.height))) {
    const auto* e = unwrap(&element);
    constexpr auto unbounded = std::numeric_limits<float>::infinity();
    const auto* s = box_style(e);
    const auto* image = dynamic_cast<const ImageElement*>(e);
    if (image || p.aspect_ratio) {
      // Zero available space is not a forced stretch. Retain the basis.
      if (!stretch_x && upper.width == 0) upper.width = unbounded;
      if (!stretch_y && upper.height == 0) upper.height = unbounded;
    }
    if (s && !image) {
      const bool horizontal = SubjectStyle(element).writing_mode.value_or(t_.writing_mode) == GridWritingMode::horizontal_tb;
      if (!stretch_y && !p.limits.height && !p.zeros.height && !s->percentage_size.height &&
          s->preferred_size.height <= 0 && std::isfinite(upper.height)) {
        if (horizontal) upper.height = unbounded;
        else if (std::isfinite(upper.width)) { // final fit, not the orthogonal width probe
          if (const auto min = vertical_minimum(element, input.scale))
            upper.height = std::max(upper.height, *min);
          else fit = Fit::height;
        }
      }
      if (!stretch_x && !p.limits.width && !p.zeros.width && !s->percentage_size.width &&
          s->preferred_size.width <= 0 && std::isfinite(upper.width)) {
        if (!horizontal) upper.width = unbounded;
        else if (const auto min = minimum_width(e, unbounded, input.scale); std::isfinite(min))
          upper.width = std::max(upper.width, min);
        else fit = Fit::width;
      }
    }
  }
  const auto floors = ratio_floors(element, {stretch_x, stretch_y}, basis, horizontal_);
  if (floors.width) upper.width = std::numeric_limits<float>::infinity();
  if (floors.height) upper.height = std::numeric_limits<float>::infinity();
  const bool probe = floors.width || floors.height || needs_item_keywords(p);
  const auto keywords = probe ? item_keywords(input, element, t_, available, basis, floors, fit_max)
                              : LayoutConstraints{};
  const bool fitted = fit != Fit::none && fit_auto_inline(input, element, basis, fit == Fit::width, parent);
  constrain_css_item(input.constraints, element, basis, keywords);
  return probe || fitted;
}

} // namespace cgpui::grid_detail
