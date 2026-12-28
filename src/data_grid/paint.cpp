#include "grid_internal.hpp"

#include "cgpui/ui/paint.hpp"

#include <algorithm>

namespace cgpui {
using namespace data_grid_detail;

void DataGrid::paint(PaintList& list, const WorkbenchTheme& theme) const {
  const auto& s = *state_;
  if (!s.ready) return;
  const auto [left, top] = s.bounds.origin;
  const auto label = [&](Rect clip, Point start, double height, const std::string& text, Color color) {
    list.push_clip(clip);
    list.fill_text({{start.x + 10, start.y + static_cast<float>(height / 2) - 9},
                    {std::max(1.0F, clip.origin.x + clip.size.width - start.x - 16), 19}},
                   color, text, theme.font, theme.font_size);
    list.pop_clip();
  };
  list.push_clip(s.bounds);
  list.fill_rect(s.bounds, theme.surface);
  list.fill_rect({{left, top}, {s.bounds.size.width, header}}, theme.surface_alt);
  list.fill_rect({{left, top}, {gutter, s.bounds.size.height}}, theme.surface_alt);
  label({{left, top}, {gutter, header}}, {left, top}, header, "#", theme.text_muted);
  for (const auto& col : s.x.slots) {
    const auto& info = s.columns[col.index];
    const bool sorted = s.query.sort_by == info.id;
    auto title = info.label;
    if (sorted) title += s.query.descending ? "  v" : "  ^";
    label({{col.low, top}, {col.high - col.low, header}}, {col.start, top}, header,
          title, sorted ? theme.accent : theme.text);
  }
  std::size_t i = 0;
  for (const auto& row : s.y.slots) {
    const double height = s.y.axis.extent(row.index);
    const float h = row.high - row.low;
    label({{left, row.low}, {gutter, h}}, {left, row.start}, height,
          std::to_string(row.index + 1), theme.text_muted);
    for (const auto& col : s.x.slots) {
      const Rect cell{{col.low, row.low}, {col.high - col.low, h}};
      const bool highlight = selected({row.index, col.index});
      if (highlight) list.fill_rect(cell, theme.selection);
      else if (row.index < s.y.frozen || col.index < s.x.frozen) list.fill_rect(cell, theme.surface_alt);
      const auto& text = s.cells[i];
      bool painted = false;
      if (s.painter) {
        const auto& info = s.columns[col.index];
        const GridCell data{{s.row_keys[i / s.x.slots.size()], info.id},
            {{col.start, row.start}, {static_cast<float>(info.width), static_cast<float>(height)}},
            text, highlight, info.read_only};
        list.push_clip(cell);
        painted = s.painter(list, data, theme);
        list.pop_clip();
      }
      if (!painted) label(cell, {col.start, row.start}, height, text, theme.text);
      ++i;
    }
    const bool frozen = row.index + 1 == s.y.frozen;
    list.fill_rect({{left, row.high - 1}, {s.bounds.size.width, 1}}, frozen ? theme.accent : theme.divider);
  }
  for (const auto& col : s.x.slots) {
    const bool frozen = col.index + 1 == s.x.frozen;
    list.fill_rect({{col.high - 1, top}, {1, s.bounds.size.height}}, frozen ? theme.accent : theme.divider);
  }
  list.fill_rect({{left + gutter - 1, top}, {1, s.bounds.size.height}}, theme.border);
  list.fill_rect({{left, top + header - 1}, {s.bounds.size.width, 1}}, theme.border);
  if (s.active) {
    if (auto rect = cell_rect(*s.active)) list.stroke_rounded_rect(*rect, theme.accent, {}, 2);
  }
  list.pop_clip();
}

} // namespace cgpui
