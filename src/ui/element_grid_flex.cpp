#include "element_grid_internal.hpp"

#include <algorithm>
#include <limits>

namespace cgpui::grid_detail {
namespace {

// §12.7.1. Inflexible tracks have already been maximized. A flexible
// track whose hypothetical share is too small freezes at its base.
double fraction(std::span<const Sizing> tracks, std::span<const float> sizes,
                double room) {
  std::vector<const Sizing*> active;
  for (std::size_t i = 0; i < tracks.size(); ++i) {
    const auto& s = tracks[i];
    if (s.flex > 0) {
      active.push_back(&s);
    } else {
      room -= sizes.empty() ? s.limit : sizes[i];
    }
  }
  // Restart even if every track froze. The divisor is then one:
  // residual space from this span can still size another flexible track.
  for (;;) {
    // A valid list can exceed FLT_MAX and its unit can be smaller than
    // FLT_TRUE_MIN. Re-sum on restart instead of subtracting frozen
    // factors from a rounded total that can hide the remaining weights.
    double weights = 0;
    for (const auto* s : active) weights += s->flex;
    const double unit = std::max(0.0, room) / std::max(1.0, weights);
    const auto frozen = std::erase_if(active, [&](const Sizing* s) {
      if (unit * s->flex >= s->base) return false;
      room -= s->base;
      return true;
    });
    if (frozen == 0) return unit;
  }
}

float share(double unit, float weight) {
  // In the indefinite case a different track can set the unit.
  constexpr double bound = std::numeric_limits<float>::max();
  return static_cast<float>(std::min(unit * weight, bound));
}

} // namespace

void intrinsic_flex(std::span<Sizing> sizing, std::span<const Contribution> items,
                    float gap) {
  double unit = 0;
  for (const auto& s : sizing) {
    if (s.maximum == GridTrack::Kind::fraction)
      unit = std::max(unit, static_cast<double>(s.base) / std::max(1.0F, s.flex));
  }
  for (const auto& c : items) {
    const auto span = sizing.subspan(c.range.start, c.range.span);
    const double gutters = (c.range.span - 1) * static_cast<double>(gap);
    unit = std::max(unit, fraction(span, {}, c.max_content - gutters));
  }
  for (auto& s : sizing) {
    if (s.flex > 0) s.limit = std::max(s.base, share(unit, s.flex));
  }
}

void expand_flex(std::span<const Sizing> sizing, std::span<float> sizes, double room) {
  const double unit = fraction(sizing, sizes, room);
  for (std::size_t i = 0; i < sizes.size(); ++i) {
    sizes[i] = std::max(sizes[i], share(unit, sizing[i].flex));
  }
}

} // namespace cgpui::grid_detail
