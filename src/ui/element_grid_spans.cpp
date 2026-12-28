#include "element_grid_internal.hpp"

#include <algorithm>
#include <cmath>
#include <limits>

namespace cgpui::grid_detail {
namespace {
using Kind = GridTrack::Kind;
constexpr float unlimited = std::numeric_limits<float>::infinity();

enum class Phase { minimum, content, limited_max, maximum, intrinsic_limit, max_limit };

bool growth(Phase p) {
  return p == Phase::intrinsic_limit || p == Phase::max_limit;
}

bool intrinsic(Kind kind) {
  return kind == Kind::automatic || kind == Kind::min_content || kind == Kind::max_content;
}

bool affected(const Sizing& s, Phase p) {
  switch (p) {
    case Phase::minimum: return intrinsic(s.minimum);
    case Phase::content: return s.minimum == Kind::min_content || s.minimum == Kind::max_content;
    case Phase::limited_max: return s.minimum == Kind::automatic || s.minimum == Kind::max_content;
    case Phase::maximum: return s.minimum == Kind::max_content;
    case Phase::intrinsic_limit: return intrinsic(s.maximum);
    case Phase::max_limit: return s.maximum == Kind::automatic || s.maximum == Kind::max_content;
  }
  return false;
}

float contribution(const Contribution& c, Phase p, SizingMode mode,
                   float automatic_cap, float intrinsic_cap) {
  if (p == Phase::content || p == Phase::intrinsic_limit) return c.min_content;
  if (p == Phase::maximum || p == Phase::max_limit) return c.max_content;
  const float automatic = std::max(c.outer_floor, std::min({automatic_cap, c.min_content, c.transfer_cap}));
  const float min = c.minimum >= 0 ? c.minimum : automatic;
  if (mode == SizingMode::layout) return min;
  const float content = p == Phase::limited_max ? c.max_content : c.min_content;
  return std::max(min, std::min(intrinsic_cap, content));
}

struct Share {
  float size;
  float increase;
  float room;
  float weight;
  bool affected;
};

// §12.5.1. Freeze tracks at their limits and redistribute any remainder.
// Flexible spans allocate the portion below a total of 1fr equally.
void fill(std::span<Share> shares, double& space, bool affected, bool weighted) {
  while (space > 0) {
    int count = 0;
    double weights = 0;
    for (const auto& s : shares) {
      if (s.affected != affected || s.room <= 0) continue;
      weights += s.weight;
      ++count;
    }
    if (!count) return;
    const double unit = space / std::max(1.0, weights);
    const double extra = std::max(0.0, 1 - weights) * space / count;
    // Track sizes are floats. Carry only the rounding error to the next
    // share so a span does not lose a line of text at an exact fit.
    double carry = 0;
    bool frozen = false;
    for (auto& s : shares) {
      if (s.affected != affected || s.room <= 0) continue;
      const double target = std::min<double>(s.room, unit * s.weight + extra);
      // Rounding a large share can dwarf the next proportional share or
      // even give space to 0fr. Keep that residual for a comparable track.
      const bool fits = !weighted || std::abs(carry) <= target * std::numeric_limits<float>::epsilon();
      const float part = std::clamp(static_cast<float>(target + (fits ? carry : 0)), 0.0F, s.room);
      const float before = s.size + s.increase;
      s.increase += part;
      carry += target - (s.size + s.increase - before);
      space -= part;
      s.room -= part;
      frozen |= s.room <= 0;
    }
    if (!frozen) {
      space = 0;
      return;
    }
  }
}

void distribute(std::span<const Sizing> tracks, std::span<Share> shares,
                std::span<float> planned, const Contribution& item, float gap,
                Phase p, SizingMode mode) {
  // Subtract the exact gutter sum from the contribution, not the
  // rounded cap: an excess base cannot shrink during flex expansion.
  double space_used = static_cast<double>(gap) * (item.range.span - 1);
  float fixed_max = static_cast<float>(space_used);
  float intrinsic_cap = fixed_max;
  bool any = false;
  bool spans_auto_minimum = false;
  for (std::size_t i = 0; i < tracks.size(); ++i) {
    const auto& s = tracks[i];
    spans_auto_minimum |= s.minimum == Kind::automatic;
    const float size = growth(p) ? s.limit : s.base;
    const bool eligible = (!item.flexible || s.maximum == Kind::fraction) && affected(s, p);
    any |= eligible;
    space_used += size;
    fixed_max += s.maximum == Kind::pixels ? s.limit : unlimited;
    // A fit-content() argument limits intrinsic contributions, but does
    // not clamp an item's automatic minimum as a fixed maximum would.
    intrinsic_cap += s.maximum == Kind::pixels ? s.limit : s.cap;
    const bool can_grow = s.unbounded || (growth(p) && s.infinitely_growable);
    const float limit = can_grow ? s.cap : std::min(s.cap, s.limit);
    shares[i] = {size, 0, limit - size, item.flexible ? s.flex : 1.0F, eligible};
  }
  if (!any) return;
  // §6.6: only an item crossing an auto minimum can have a content-based
  // automatic minimum, and multi-track spans must not cross a flex track.
  const bool content_based = spans_auto_minimum && (!item.flexible || item.range.span == 1);
  const float automatic_cap = content_based ? fixed_max : 0;
  double space = contribution(item, p, mode, automatic_cap, intrinsic_cap) - space_used;
  fill(shares, space, true, item.flexible);
  if (!item.flexible) fill(shares, space, false, false);

  if (space > 0) {
    // Beyond limits, prefer intrinsic maxima (max-content maxima when
    // accommodating max-content). fit-content becomes fixed at its cap.
    const bool max = p == Phase::maximum || p == Phase::limited_max;
    for (std::size_t i = 0; i < tracks.size(); ++i) {
      auto& share = shares[i];
      const auto& s = tracks[i];
      const bool preferred = intrinsic(s.maximum) && (!max || s.maximum != Kind::min_content);
      share.room = preferred ? s.cap - share.size - share.increase : 0;
    }
    fill(shares, space, true, item.flexible);
    if (!growth(p) && space > 0) {
      for (auto& s : shares) s.room = unlimited;
      fill(shares, space, true, item.flexible);
    }
  }
  for (std::size_t i = 0; i < tracks.size(); ++i) {
    // Include increases assigned to otherwise non-affected tracks by the
    // second fill; only the original affected set can become finite at 0.
    if (shares[i].affected || shares[i].increase > 0)
      planned[i] = std::max(planned[i], shares[i].increase);
  }
}

} // namespace

void resolve_spans(std::span<Sizing> sizing, std::span<const Contribution> items,
                   float gap, SizingMode mode) {
  std::vector<float> planned(sizing.size());
  std::vector<Share> shares(sizing.size());
  for (const auto p : {Phase::minimum, Phase::content, Phase::limited_max, Phase::maximum,
                       Phase::intrinsic_limit, Phase::max_limit}) {
    if (p == Phase::limited_max && mode != SizingMode::max_content) continue;
    if (growth(p) && items.front().flexible) break;

    // Distinguish untouched tracks from those whose infinite growth limit
    // becomes finite even though their planned increase is zero.
    std::ranges::fill(planned, -1.0F);
    for (const auto& item : items) {
      const auto [start, span] = item.range;
      distribute(sizing.subspan(start, span), std::span(shares).first(span),
                 std::span(planned).subspan(start, span), item, gap, p, mode);
    }
    for (std::size_t i = 0; i < sizing.size(); ++i) {
      auto& s = sizing[i];
      if (p == Phase::max_limit) s.infinitely_growable = false;
      if (planned[i] < 0) continue;
      if (growth(p)) {
        s.infinitely_growable = p == Phase::intrinsic_limit && s.unbounded;
        s.unbounded = false;
        s.limit += planned[i];
      } else {
        s.base += planned[i];
        s.limit = std::max(s.limit, s.base);
      }
    }
  }
}

} // namespace cgpui::grid_detail
