#include "panel.hpp"

#include "cgpui/ui/style_values.hpp"

#include <format>

namespace inspector {
using namespace cgpui;
namespace {
constexpr Color columns = rgb(107, 232, 208);
constexpr Color rows = rgb(255, 194, 115);

std::string names(const GridAxisSample& axis, std::size_t line) {
  std::string result;
  if (line < axis.names.size()) {
    for (const auto& name : axis.names[line]) {
      if (result.size() + name.size() > 24) return result + "...";
      if (!result.empty()) result += " ";
      result += name;
    }
  }
  return result.empty() ? "-" : result;
}

void axis_legend(PaintList& list, const GridAxisSample& axis, float y,
                 Color color, std::string_view label) {
  const auto detail = axis.stacking ? std::format("stacking   /   gap {:g}", axis.gap) :
      std::format("{}   /   gap {:g}{}", axis.tracks.size(), axis.gap, axis.inherited ? "   /   subgrid" : "");
  list.fill_text({{558, y}, {248, 24}}, color, std::format("{}   {}", label, detail), {}, 14);
}

void outline_tracks(PaintList& list, const devtools::Preview& preview,
                    const GridAxisSample& axis, Color color) {
  if (axis.stacking) return;
  color.a = 0.62F;
  for (const auto& track : axis.tracks) {
    if (auto box = preview.outline(track.bounds)) list.stroke_rounded_rect(*box, color, {}, 1);
  }
}
} // namespace

void Panel::paint_grid(PaintList& list) const {
  list.fill_rounded_rect({{16, 460}, {808, 82}}, rgb(28, 37, 54), BorderRadii::all(8));
  const auto line = [&](float y, const std::string& text, Color color = rgb(205, 220, 239)) {
    list.fill_text({{32, y}, {778, 22}}, color, text, {}, 14);
  };
  const auto* grid = selected_ ? grid_sample(*selected_) : nullptr;
  if (!grid) return line(472, frame_->grid_samples_incomplete
      ? "Incomplete grid samples" : "Select a grid to inspect tracks.");
  axis_legend(list, grid->columns, 386, columns, "Columns");
  axis_legend(list, grid->rows, 416, rows, "Rows");
  const auto cols = grid->columns.stacking ? 0 : grid->columns.tracks.size();
  const auto count = cols + (grid->rows.stacking ? 0 : grid->rows.tracks.size());
  if (!count) return line(472, "This grid has no tracks.");
  const auto current = command_ % count;
  const bool column = current < cols;
  const auto& axis = column ? grid->columns : grid->rows;
  const auto index = column ? current : current - cols;
  const auto& track = axis.tracks[index];
  const auto offset = static_cast<int>(index) - axis.explicit_start;
  const auto kind = axis.inherited ? "subgrid" :
      offset < 0 || offset >= axis.explicit_count ? "implicit" : "explicit";
  const Color accent = column ? columns : rows;

  list.push_clip(preview_.image);
  outline_tracks(list, preview_, grid->columns, columns);
  outline_tracks(list, preview_, grid->rows, rows);
  if (auto active = preview_.outline(track.bounds)) {
    Color tint = accent;
    tint.a = 0.15F;
    list.fill_stroked_rounded_rect(*active, tint, {}, accent, 3);
  }
  list.pop_clip();

  const float breadth = axis.horizontal ? track.bounds.size.width : track.bounds.size.height;
  const auto separation = index + 1 < axis.tracks.size()
      ? std::format("{:g}", track.separation_after) : "-";
  line(470, std::format("{} {}/{}   /   {}{}   /   {:.2f} px{}   /   gap {:g}   /   separation {}{}",
      column ? "Column" : "Row", index + 1, axis.tracks.size(), axis.horizontal ? "X" : "Y",
      axis.reversed ? " reversed" : "", breadth, track.collapsed ? " collapsed" : "",
      axis.gap, separation, frame_->grid_samples_incomplete ? "   (partial)" : ""), accent);
  line(504, std::format("F6   {} of {}   /   {} lines    [{}]   to   [{}]",
      current + 1, count, kind, names(axis, index), names(axis, index + 1)));
}
} // namespace inspector
