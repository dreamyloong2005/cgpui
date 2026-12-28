#include "element_grid_interpolation_internal.hpp"
#include "grid_track_sections_internal.hpp"
#include "grid_repeat_order_internal.hpp"

#include <span>
#include <type_traits>

namespace cgpui::grid_detail {
namespace {

template <typename Track>
struct Section {
  // Zero denotes an ordinary track, not an explicit repeat(1, ...).
  int count;
  std::span<Track> tracks;
};

// Grid §7.2.5: walk the computed list without expanding repeat(). Both
// GridTrack::repeat and an inserted GridRepeat can represent one section.
struct Cursor {
  const RepeatOrder& order;
  std::size_t index = 0, group = 0;

  auto next(auto& grid, bool columns) {
    auto& list = columns ? grid.columns : grid.rows;
    auto& groups = columns ? grid.column_repeats : grid.row_repeats;
    using Item = Section<std::remove_reference_t<decltype(list.front())>>;
    if (group < order.size() && groups[order[group]].before == static_cast<int>(index)) {
      auto& g = groups[order[group++]];
      if (g.mode != GridTrack::Repeat::fixed || g.tracks.empty() || g.count <= 0)
        return Item{-1, {}};
      return Item{ordinary_track(g) ? 0 : g.count, g.tracks};
    }
    if (index == list.size()) return Item{group == order.size() ? 0 : -1, {}};
    auto& t = list[index++];
    if (t.repeat_mode != GridTrack::Repeat::fixed || t.repetitions <= 0) return Item{-1, {}};
    return Item{t.repetitions == 1 ? 0 : t.repetitions, {&t, 1}};
  }
};

bool compatible(const GridTemplate& a, const GridTemplate& b, bool columns, Cursor left, Cursor right) {
  for (;;) {
    const auto x = left.next(a, columns);
    const auto y = right.next(b, columns);
    if (x.count < 0 || x.count != y.count || x.tracks.size() != y.tracks.size()) return false;
    if (x.tracks.empty()) return true;
  }
}

// Grid 1/2 §7.6: implicit patterns are independent of the explicit
// track-list shape. Combine the computed sizes, not their used copies.
void mix_implicit(std::span<GridTrack> out, std::span<const GridTrack> a,
                  std::span<const GridTrack> b, GridMix mix) {
  if (a.size() != b.size()) return;
  for (std::size_t i = 0; i < a.size(); ++i) out[i] = mix_track(a[i], b[i], mix);
}

} // namespace

void mix_tracks(GridTemplate& result, const GridTemplate& a, const GridTemplate& b,
                GridMix mix, bool columns) {
  if (columns) mix_implicit(result.auto_columns, a.auto_columns, b.auto_columns, mix);
  else mix_implicit(result.auto_rows, a.auto_rows, b.auto_rows, mix);
  if (columns ? (a.subgrid_columns || b.subgrid_columns)
              : (a.subgrid_rows || b.subgrid_rows)) return;
  // Grid §7.2.3.3: validate the entire axis before changing even its prefix.
  const RepeatOrder first(a, columns), second(b, columns);
  Cursor left{first}, right{second}, out{mix.use_to() ? second : first};
  if (!compatible(a, b, columns, left, right)) return;
  for (;;) {
    auto dest = out.next(result, columns).tracks;
    if (dest.empty()) return;
    const auto x = left.next(a, columns).tracks;
    const auto y = right.next(b, columns).tracks;
    for (std::size_t i = 0; i < dest.size(); ++i) dest[i] = mix_track(x[i], y[i], mix);
  }
}

} // namespace cgpui::grid_detail
