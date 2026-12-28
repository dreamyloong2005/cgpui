#include "element_grid_fragment_spans_internal.hpp"

#include <algorithm>
#include <cmath>

namespace cgpui::grid_detail {

// Translate an interval along the logical progression back into the
// continuous, already relatively-positioned source rectangle.
Rect fragment_interval(const FragmentAxis& axis, Rect box, float start, float length) {
  const float move = axis.reversed ? axis.extent(box) - start - length : start;
  (axis.width ? box.origin.x : box.origin.y) += move;
  (axis.width ? box.size.width : box.size.height) = length;
  return box;
}

Result<double> FragmentSpans::slice(const FragmentAxis& current, const FragmentItem& item,
                                     float delta, bool stretch, double& position, FragmentWriter& writer) const {
  const float origin = tracks.offsets[item.first] + delta;
  const auto first = tracks.offsets.begin();
  // Stretched boxes start at the first line even if zero tracks put
  // multiple forced boundaries at that same continuous coordinate.
  const auto anchor = stretch || delta < 0 ? item.first : static_cast<std::size_t>(
      std::upper_bound(first + item.first, first + starts.size(), origin) - first - 1);
  auto cut = std::upper_bound(cuts.begin(), cuts.end(), anchor);
  float from = origin;
  position = starts[anchor] + (origin - tracks.offsets[anchor]);
  if (!stretch && cut != cuts.end() && *cut == anchor + 1 &&
      origin >= tracks.offsets[anchor] + tracks.sizes[anchor]) {
    position = starts[*cut];
    from = tracks.offsets[*cut];
    ++cut;
  }
  // The first piece may precede a cut consumed by the final track.
  auto axis = current;
  axis.fragment_start = cut == cuts.begin() ? first_fragment : starts[cut[-1]];
  const float length = axis.extent(item.bounds);
  if (item.nested) return nested(axis, item, origin, position, {cut, cuts.end()}, writer);
  if (!length && !stretch) return axis.slice(item, position, writer);

  // For opaque items map the continuous source across actual parent cuts.
  // Grid §11.1 suppresses the gutter on both sides of a break, including
  // forced ones. A stretched background skips this source strip, but
  // suppressing a parent gutter must not remove fixed-size item content.
  double dest = position;
  float consumed = 0;
  while (consumed <= length) {
    const float left = length - consumed;
    if (dest >= axis.stop) return dest;
    const double used = dest < axis.fragment_start ? dest - axis.fragment_start : std::fmod(dest, axis.page);
    const float room = axis.page - static_cast<float>(used);
    const float edge = cut == cuts.end() ? left : tracks.offsets[*cut-1] + tracks.sizes[*cut-1] - from;
    const float amount = std::min({left, edge, room});
    const bool boundary = amount == edge && cut != cuts.end();
    if (!(amount >= 0) || (!amount && left && !boundary)) break;
    auto piece = item;
    piece.bounds = fragment_interval(axis, item.bounds, consumed, amount);
    const auto end = axis.slice(piece, dest, writer);
    if (!end || (amount == left && !(stretch && boundary))) return end;
    consumed += amount;
    if (boundary) {
      writer.flow.slices.back().forced_after = points[*cut] == GridBreak::force;
      dest = starts[*cut];
      axis.fragment_start = dest;
      from = tracks.offsets[*cut];
      ++cut;
      if (stretch) consumed = from - origin;
    } else {
      dest = *end;
      from += amount;
    }
  }
  return std::unexpected(Error{ErrorCode::invalid_argument, "Invalid Grid span clip"});
}

} // namespace cgpui::grid_detail
