#include "grid_css_internal.hpp"
#include "grid_css_integer_internal.hpp"
#include "grid_limits_internal.hpp"

#include <algorithm>
#include <utility>

namespace cgpui::grid_css {
namespace {

// Layout bounds the number of tracks but a repeated line can still contain
// many long names. Limit the copies before parsing or layout expands them.
constexpr std::size_t name_budget = 16 * 1024 * 1024;
using Mode = Track::Repeat;

void reserve_names(Cursor& in, const GridRepeat& group, std::size_t& budget) {
  const auto width = group.tracks.empty() ? group.names.size() : group.tracks.size();
  const auto limit = group.tracks.empty() ? grid_detail::axis_limit : grid_detail::track_limit;
  const auto maximum = limit / width + 1;
  const auto copies = group.mode == Mode::fixed
      ? std::min(maximum, static_cast<std::size_t>(group.count)) : maximum;
  for (const auto& line : group.names) {
    for (const auto& name : line) {
      const auto bytes = sizeof(std::string) + name.size();
      if (bytes > budget / copies) in.fail("expanded line names exceed supported size");
      budget -= bytes * copies;
    }
  }
}

bool fixed(Track t) {
  using K = Track::Kind;
  const auto absolute = [](K k) { return k == K::pixels || k == K::percentage; };
  return absolute(t.kind) ||
      (t.kind == K::minmax && (absolute(t.minimum) || absolute(t.maximum)));
}

void repeat_prefix(Cursor& in, GridRepeat& group) {
  if (!in.at(Kind::function) || !equal(in.peek().text, "repeat")) in.fail("expected repeat()");
  in.next();
  if (in.take("auto-fill")) group.mode = Mode::fill;
  else if (in.take("auto-fit")) group.mode = Mode::fit;
  else {
    const bool calculated = in.at(Kind::function);
    group.count = clamped_integer(in);
    if (calculated && group.count <= 0) group.count = 1;
    if (group.count <= 0) in.fail("expected a positive repeat count");
  }
  in.expect(',');
}

void subgrid_lines(Cursor& in, GridLineNames& lines, std::vector<GridRepeat>& groups) {
  auto budget = name_budget;
  bool automatic = false;
  while (!in.empty()) {
    if (in.accept('[')) {
      names(in, lines.emplace_back());
    } else if (in.at(Kind::function)) {
      GridRepeat group{.before = static_cast<int>(lines.size())};
      repeat_prefix(in, group);
      while (in.accept('[')) names(in, group.names.emplace_back());
      if (group.names.empty()) in.fail("expected subgrid line names");
      in.expect(')');
      reserve_names(in, group, budget);
      if (group.mode == Mode::fit || (group.mode == Mode::fill && automatic))
        in.fail("subgrid allows at most one auto-fill and no auto-fit");
      if (group.mode == Mode::fill) automatic = true;
      // §7.2.5 preserves repeat notation, even with a fixed count.
      // Expand it only after the parent assigns the used span.
      groups.push_back(std::move(group));
    } else break;
  }
}

void pattern(Cursor& in, GridRepeat& group) {
  repeat_prefix(in, group);
  group.names.emplace_back();
  if (in.accept('[')) names(in, group.names.back());
  do {
    group.tracks.push_back(track_size(in));
    group.names.emplace_back();
    if (in.accept('[')) names(in, group.names.back());
  } while (!in.accept(')'));
}

} // namespace

void names(Cursor& in, std::vector<std::string>& line) {
  while (!in.accept(']')) line.push_back(in.name());
}

bool intrinsic_repeat(const std::vector<GridRepeat>& groups) {
  return std::ranges::any_of(groups, [](const GridRepeat& g) {
    return g.mode != Mode::fixed && !std::ranges::all_of(g.tracks, fixed);
  });
}

void suppress_intrinsic_repeat(Tracks& tracks, GridLineNames& names, std::vector<GridRepeat>& groups) {
  if (!intrinsic_repeat(groups)) return;
  tracks.clear();
  names.clear();
  groups.clear();
}

void track_list(Cursor& in, GridTemplate& g, bool columns, bool explicit_only) {
  auto& tracks = columns ? g.columns : g.rows;
  auto& groups = columns ? g.column_repeats : g.row_repeats;
  auto& lines = columns ? g.column_names : g.row_names;
  auto& subgrid = columns ? g.subgrid_columns : g.subgrid_rows;
  tracks.clear();
  groups.clear();
  lines.clear();
  subgrid = false;
  if (!explicit_only && in.take("none")) return;
  if (!explicit_only && in.take("subgrid")) {
    subgrid = true;
    return subgrid_lines(in, lines, groups);
  }
  lines.emplace_back();
  if (in.accept('[')) names(in, lines.back());
  bool automatic = false, all_fixed = true;
  auto budget = name_budget;
  while (!in.empty() && (!in.at(Kind::symbol) || in.peek().text != "/")) {
    const bool repeat = in.at(Kind::function) && equal(in.peek().text, "repeat");
    if (!repeat && groups.empty()) {
      tracks.push_back(track_size(in));
      all_fixed &= fixed(tracks.back());
      lines.emplace_back();
      if (in.accept('[')) names(in, lines.back());
      continue;
    }
    // After a dynamic repeat, absolute indices of later lines depend on
    // the available width. Preserve their sequence as one-copy patterns.
    if (explicit_only) in.fail("repeat is not allowed in an explicit area template");
    GridRepeat group{.before = static_cast<int>(tracks.size())};
    if (repeat) pattern(in, group);
    else group.tracks.push_back(track_size(in));
    reserve_names(in, group, budget);
    if (group.mode != Mode::fixed) {
      if (automatic) in.fail("multiple auto-repeats");
      automatic = true;
    }
    // Grid 3 §3.1.1 widens only <auto-repeat> to <track-size>. The
    // surrounding list still requires <fixed-size> and <fixed-repeat>.
    if (group.mode == Mode::fixed || in.context.profile == GridCssProfile::grid)
      all_fixed &= std::ranges::all_of(group.tracks, fixed);
    if (in.accept('[')) names(in, group.after_names);
    groups.push_back(std::move(group));
  }
  if (tracks.empty() && groups.empty()) in.fail("missing track list");
  if (automatic && !all_fixed) in.fail("auto-repeat requires fixed track breadths");
}

void implicit_list(Cursor& in, Tracks& tracks) {
  tracks.clear();
  do {
    tracks.push_back(track_size(in));
  } while (!in.empty() && !in.at(Kind::symbol));
}

} // namespace cgpui::grid_css
