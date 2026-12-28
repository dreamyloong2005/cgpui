#include "element_grid_internal.hpp"

#include <algorithm>

namespace cgpui::grid_detail {
namespace {
using Kind = GridTrack::Kind;

GridTrack track_at(const AxisSpec& spec, int index) {
  if (index >= 0 && index < spec.count()) return spec.tracks[index];
  if (spec.implicit.empty()) return GridTrack::auto_size();
  const int count = static_cast<int>(spec.implicit.size());
  // An area-only track consumes an entry from grid-auto-*. The next
  // implicit track continues that sequence rather than restarting it.
  const int offset = index < 0 ? index : index - spec.count() + spec.area_tracks;
  return spec.implicit[(offset % count + count) % count];
}

void maximize(const std::vector<Sizing>& sizing, std::vector<float>& sizes,
              double free) {
  std::vector<std::size_t> grow;
  for (std::size_t i = 0; i < sizes.size(); ++i) {
    if (!sizing[i].flex && sizing[i].limit > sizes[i]) grow.push_back(i);
  }
  while (!grow.empty() && free > 0) {
    const float share = static_cast<float>(free / grow.size());
    const auto previous = grow.size();
    std::erase_if(grow, [&](std::size_t i) {
      const float increment = std::min(share, sizing[i].limit - sizes[i]);
      sizes[i] += increment;
      free -= increment;
      return sizes[i] >= sizing[i].limit;
    });
    if (previous == grow.size()) break;
  }
}

} // namespace

Axis::Axis(const AxisSpec& spec, const Plan& plan, bool columns)
    : gap(spec.gap), percent(spec.gap_percent), gap_offset(spec.gap_offset),
      gap_calculation(spec.gap_calculation), distribution(spec.distribution),
      definite(spec.available.has_value()), inherited(spec.inherited),
      inherited_sizes(spec.inherited_sizes), indefinite(spec.indefinite) {
  const int count = columns ? plan.columns : plan.rows;
  const int before = columns ? plan.before_columns : plan.before_rows;
  sizes.resize(count);
  offsets.resize(count);
  names.resize(count + 1);
  std::copy(spec.names.begin(), spec.names.end(), names.begin() + before);
  std::vector<bool> occupied(count);
  for (const auto& item : plan.items) {
    const auto r = columns ? item.columns : item.rows;
    std::fill(occupied.begin() + r.start, occupied.begin() + r.end(), true);
  }
  for (int i = 0; i < count; ++i) {
    const int n = i - before;
    auto track = track_at(spec, n);
    if (spec.automatic_minimum && track.kind == Kind::fraction) {
      track = GridTrack::minmax(GridTrack::auto_size(), track);
    }
    tracks.push_back(track);
    if (!occupied[i] && n >= 0 && n < spec.count() && spec.auto_fit[n]) {
      sizing.push_back({.collapsed = true});
    } else {
      sizing.push_back(initialize(track, spec.available));
    }
  }
  // An auto block size with only a maximum is still indefinite. Only
  // percentages, flexible tracks and cyclic gaps require the final used
  // size to feed back into row sizing (Grid §12.1, §12.7).
  intrinsic_block_max = !columns && spec.automatic_minimum && !definite &&
      spec.repeat_max && percent == 0 && !gap_calculation &&
      std::ranges::none_of(tracks, [](const GridTrack& t) {
        const auto upper = t.kind == Kind::minmax ? t.maximum : t.kind;
        return upper == Kind::fraction || upper == Kind::percentage || upper == Kind::fit_percent ||
               (t.kind == Kind::minmax && t.minimum == Kind::percentage);
      });
}

bool Axis::needs_measurement() const {
  return std::ranges::any_of(tracks, [this](GridTrack t) {
    if (t.kind == Kind::fraction) return !definite;
    if (t.kind == Kind::percentage) return !definite;
    return t.kind != Kind::pixels;
  });
}

double Axis::gutter_size() const {
  const int count = static_cast<int>(std::ranges::count(sizing, false, &Sizing::collapsed));
  return std::max(0, count - 1) * static_cast<double>(gap);
}

float Axis::extent() const {
  double total = gutter_size();
  for (const auto& s : sizing) total += s.limit;
  return static_cast<float>(total);
}

void Axis::fit(float available) {
  if (inherited) {
    position_inherited();
    return;
  }
  indefinite.clear();
  if (intrinsic_block_max && extent() > available) {
    // The maximum clamps the container, not its intrinsic rows. Align
    // their overflow in the clamped box, not in the natural-sized box.
    std::ranges::transform(sizing, sizes.begin(), &Sizing::limit);
    position(available);
    return;
  }
  if (!definite) {
    resolve_percentages(available);
    // An intrinsic extent is rounded to float at the box boundary. If
    // all resolved limits fit exactly at that precision, retain them:
    // re-distributing the rounded total can shrink the final growable
    // track or manufacture space for stretch. Flexible tracks still
    // require the separate fraction calculation below.
    double natural = gutter_size();
    bool flexible = false;
    for (const auto& s : sizing) {
      natural += s.limit;
      flexible |= s.maximum == Kind::fraction;
    }
    if (!flexible && static_cast<float>(natural) == available) {
      std::ranges::transform(sizing, sizes.begin(), &Sizing::limit);
      position(natural);
      return;
    }
  }
  // Keep gutters and fixed tracks at the same precision until both
  // have been deducted. Their residual can be much smaller than either.
  const double room = available - gutter_size();
  double free = room;
  for (std::size_t i = 0; i < sizes.size(); ++i) {
    sizes[i] = sizing[i].base;
    free -= sizes[i];
  }
  maximize(sizing, sizes, free);
  expand_flex(sizing, sizes, room);
  position(available);
}

float Axis::length(Range range) const {
  const int last = range.end() - 1;
  const float size = inherited ? inherited_sizes[last] : sizes[last];
  if (range.span == 1) return positive(size);
  return positive(static_cast<float>(offsets[last] - offsets[range.start] + size));
}

std::vector<float> Axis::snapshot_offsets() const {
  std::vector<float> result;
  result.reserve(offsets.size());
  for (const double x : offsets) result.push_back(static_cast<float>(x));
  return result;
}

} // namespace cgpui::grid_detail
