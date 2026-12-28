#include "element_grid_baseline_gaps_internal.hpp"
#include "element_grid_internal.hpp"

#include <algorithm>

namespace cgpui::grid_detail {

GapProjection::GapProjection(const GapProjection* outer, const SharedAxis& from, const AxisSpec& local,
                             float start, float end, float gutter, bool custom)
    : outer_(outer), current_{{}, from.range, start, end, gutter, from.reverse, custom,
                              local.gap, local.gap_percent, local.gap_offset, local.gap_calculation},
      needed_((outer && outer->needed_) || (from.range.span > 1 && (custom || gutter != 0))) {
  if (outer) {
    const auto& parent = outer->current_;
    current_.range.start = parent.reverse ? parent.range.end() - from.range.end()
                                          : parent.range.start + from.range.start;
    current_.reverse ^= parent.reverse;
  }
  if (current_.reverse) std::swap(current_.start, current_.end);
}

// Allocate only when an actual participant needs the path, at most
// once per shared grid regardless of the number of descendants.
std::shared_ptr<const BaselineGap> GapProjection::save() const {
  if (!saved_) {
    auto node = std::make_shared<BaselineGap>(current_);
    if (outer_) node->parent = outer_->save();
    saved_ = std::move(node);
  }
  return saved_;
}

std::shared_ptr<const BaselineGap> GapProjection::capture() const {
  return needed_ ? save() : nullptr;
}

namespace {

struct Insets {
  float start = 0, end = 0, gutter = 0;
};

struct Projection {
  Range range;
  float gap;
  Insets intrinsic, used;

  Insets edges(Range item, Insets in) const {
    return {item.start == range.start ? in.start : in.gutter,
            item.end() == range.end() ? in.end : in.gutter, in.gutter};
  }
};

Projection resolve(const BaselineGap& path, const Axis& axis) {
  const auto parent = path.parent ? resolve(*path.parent, axis)
      : Projection{path.range, std::max(axis.gap, axis.distributed_gap)};
  auto intrinsic = parent.edges(path.range, parent.intrinsic);
  auto used = parent.edges(path.range, parent.used);
  intrinsic.start += path.start;
  intrinsic.end += path.end;
  used.start += path.start;
  used.end += path.end;
  // Grid §9: the percentage basis is the shared grid's own content
  // box, including the half-gutter effects of all enclosing subgrids.
  const float basis = positive(axis.length(path.range) - used.start - used.end);
  const float gap = !path.custom ? parent.gap : path.calculation || path.percent
      ? breadth(GridTrack::Kind::percentage, path.percent, basis, path.offset, path.calculation)
      : path.gap;
  intrinsic.gutter += path.intrinsic_gutter;
  used.gutter += (gap - parent.gap) / 2;
  return {path.range, gap, intrinsic, used};
}

} // namespace

void resolve_baseline_gaps(Contribution& c, const Axis& axis) {
  const auto frame = resolve(*c.baseline_gaps, axis);
  const auto was = frame.edges(c.range, frame.intrinsic);
  const auto now = frame.edges(c.range, frame.used);
  const float start = now.start - was.start, end = now.end - was.end;
  const float extra = start + end;
  c.baseline_distance += c.last_baseline ? end : start;
  c.baseline_extent += extra;
  if (c.baseline_inset) *c.baseline_inset += extra;
  if (c.synthetic_extent >= 0) c.synthetic_extent += extra;
  c.min_content += extra;
  c.max_content += extra;
}

} // namespace cgpui::grid_detail
