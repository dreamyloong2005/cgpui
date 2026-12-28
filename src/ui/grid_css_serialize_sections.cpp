#include "grid_css_serialize_internal.hpp"
#include "grid_repeat_order_internal.hpp"

#include <algorithm>

namespace cgpui::grid_css {
namespace {

// GridRepeat::before indexes the unexpanded list. In contrast, typed
// column_names/row_names prefix each *expanded* line, including a junction
// where the previous copy's last names precede the next copy's first.
struct Sections {
  const GridLineNames& lines;
  std::string text;
  std::vector<std::string> pending;
  std::size_t line = 0;

  void merge(const std::vector<std::string>& names) {
    pending.insert(pending.end(), names.begin(), names.end());
  }

  void emit(const std::string& token, std::size_t width) {
    if (line < lines.size()) pending.insert(pending.begin(), lines[line].begin(), lines[line].end());
    if (!pending.empty()) {
      if (!text.empty()) text += ' ';
      text += line_names_text(pending);
      pending.clear();
    }
    if (!text.empty() && !token.empty()) text += ' ';
    text += token;
    line += width;
  }

  void copy(const GridRepeat& group) {
    for (std::size_t i = 0; i <= group.tracks.size(); ++i) {
      if (i < group.names.size()) merge(group.names[i]);
      if (i < group.tracks.size()) emit(size_text(group.tracks[i]), 1);
    }
  }

  void repeat(const GridRepeat& group) {
    const auto width = group.tracks.size();
    if (group.mode != GridTrack::Repeat::fixed || !width) {
      // Auto-repeat has no definite length before layout. Its suffix
      // names are stored relative to the pattern, never by absolute index.
      emit(pattern_text(group, group.count), width);
      return;
    }
    const bool trailing = group.names.size() > width && !group.names[width].empty();
    for (int left = std::max(group.count, 1); left > 0;) {
      // Keep whole untouched runs in repeat() form, even for INT_MAX.
      // A typed name at the very end requires splitting only when it
      // must come *before* a trailing name inside the pattern.
      const auto end = line + width * left;
      auto next = line + 1;
      while (next < end && next < lines.size() && lines[next].empty()) ++next;
      const bool split = next < lines.size() && !lines[next].empty() &&
                         (next < end || (next == end && trailing));
      const int run = split ? static_cast<int>((next - line - 1) / width) : left;
      if (!run || (run == 1 && group.count > 1)) {
        copy(group);
        --left;
      } else {
        emit(pattern_text(group, run), width * run);
        left -= run;
      }
    }
  }

  void base(GridTrack track) {
    if (track.repeat_mode == GridTrack::Repeat::fixed && track.repetitions > 1) {
      const int copies = track.repetitions;
      track.repetitions = 1;
      repeat({.tracks = {track}, .count = copies});
    } else emit(size_text(track), 1);
  }
};
} // namespace

std::string track_text(const GridTemplate& grid, bool columns) {
  const auto& tracks = columns ? grid.columns : grid.rows;
  const auto& lines = columns ? grid.column_names : grid.row_names;
  const auto& groups = columns ? grid.column_repeats : grid.row_repeats;
  const bool subgrid = columns ? grid.subgrid_columns : grid.subgrid_rows;
  const GridLineNames empty;
  Sections out{subgrid ? empty : lines, subgrid ? "subgrid" : ""};
  // §7.2.3.1: names adjoining a <name-repeat> occupy separate lines,
  // even where two typed repeats meet without an intervening base line.
  const auto boundary = [&](const auto& names) {
    if (!subgrid) out.merge(names);
    else if (!names.empty()) out.emit(line_names_text(names), 0);
  };
  const auto n = subgrid ? lines.size() : tracks.size();
  const grid_detail::RepeatOrder ordered(grid, columns);
  std::size_t g = 0;
  for (std::size_t i = 0; i <= n; ++i) {
    while (g < ordered.size() && groups[ordered[g]].before == static_cast<int>(i)) {
      const auto& group = groups[ordered[g++]];
      boundary(group.before_names);
      out.repeat(group);
      boundary(group.after_names);
    }
    if (i == n) break;
    if (subgrid) out.emit(line_names_text(lines[i]), 0);
    else out.base(tracks[i]);
  }
  out.emit({}, 0);
  return out.text.empty() ? "none" : out.text;
}
} // namespace cgpui::grid_css
