#include "element_grid_transfer_minimum_internal.hpp"

#include "element_grid_limits_internal.hpp"
#include "element_grid_ratio_internal.hpp"
#include "cgpui/ui/element_image_nodes.hpp"

#include <algorithm>
#include <cmath>

namespace cgpui::grid_detail {

// §6.6 uses fixed sizing functions, not the fitted track widths. In
// particular the opposite pass may already have expanded a minmax()
// track past its authored maximum, or added space between tracks.
std::optional<float> fixed_track_maximum(const Axis& axis, const AxisSpec& spec, int index) {
  if (axis.inherited) {
    if (spec.inherited_maxima.empty()) return {}; // geometry-only lane snapshot
    return spec.inherited_maxima[index];
  }
  if (axis.tracks.empty()) return {};
  const auto sizing = initialize(axis.tracks[index], spec.available);
  if (sizing.maximum != GridTrack::Kind::pixels) return {}; // includes fit-content()
  return sizing.limit;
}

float fixed_track_gap(const AxisSpec& spec) {
  return spec.inherited ? spec.inherited_fixed_gap : spec.gap;
}

namespace {

std::optional<double> fixed_extent(const ParentTracks& parent, bool width) {
  const bool columns = width == parent.spec->horizontal;
  const auto range = columns ? parent.column_range : parent.row_range;
  const auto& axis = columns ? *parent.columns : *parent.rows;
  const auto& spec = columns ? parent.spec->columns : parent.spec->rows;
  if (!range.definite() || range.span < 1) return {};
  if (!axis.indefinite.empty() && axis.indefinite[range.start] != axis.indefinite[range.end()]) return {};
  double sum = static_cast<double>(fixed_track_gap(spec)) * (range.span - 1);
  for (int i = range.start; i < range.end(); ++i) {
    const auto maximum = fixed_track_maximum(axis, spec, i);
    if (!maximum) return {};
    sum += *maximum;
  }
  return std::max(0.0, sum);
}

} // namespace

void cap_transfer_minimum(Contribution& item, const Element& element, bool width,
                          Size fit_max, const ParentTracks& parent) {
  set_css_minimum(item, element, width, fit_max);
  if (item.minimum >= 0 || parent.projection) return;
  const auto* image = dynamic_cast<const ImageElement*>(unwrap(&element));
  if (!image) return;
  const auto& p = element.grid_placement();
  const auto& style = image->style_state().base;
  const auto opposite = fixed_extent(parent, !width);
  if (!opposite || !preferred_item_size(p, style, !width, static_cast<float>(*opposite))) return;
  const auto [w, h] = image_ratio(*image, p.aspect_ratio);
  if (!(w > 0 && h > 0)) return;

  // The measured image already includes both axes' definite min/max
  // clamps. Bound only the automatic minimum; §12.5 still needs the
  // unreduced min-/max-content sizes and the image can still overflow.
  const auto& m = style.margin;
  const auto& pad = style.padding;
  const double x = m.left + pad.left + pad.right + m.right;
  const double y = m.top + pad.top + pad.bottom + m.bottom;
  const double content = std::max(0.0, *opposite - (width ? y : x));
  const double cap = width ? content * w / h + x : content * h / w + y;
  if (std::isfinite(cap) && cap < item.min_content)
    item.transfer_cap = static_cast<float>(std::max(0.0, cap));
}

} // namespace cgpui::grid_detail
