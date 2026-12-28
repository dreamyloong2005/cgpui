#include "panels.hpp"

#include "period.hpp"

#include <algorithm>

namespace lab::workbench {
using namespace cgpui;

void Panels::paint(PaintList& list, PanelId panel, Rect bounds, const WorkbenchTheme& theme) {
  const auto [x, y] = bounds.origin;
  const auto [width, height] = bounds.size;
  const auto label = [&](float dx, float dy, float w, std::string_view text, Color color) {
    if (w <= 0) return;
    const Rect line{{x + dx, y + dy}, {w, 21}};
    list.push_clip(line);
    list.fill_text(line, color, text, theme.font, 13);
    list.pop_clip();
  };
  const auto iso = [](CivilDate date) { return format_date(date, DateLocale::english); };
  if (panel == dates) {
    if (calendar_ready_) picker.paint(list, theme);
    else label(12, 14, width - 24, "Enlarge this pane to 324 x 404", theme.text_muted);
    if (height > 570) {
      label(18, 535, width - 36, "8 records per day  /  " + iso(posting_date(1)) + " - " +
            iso(posting_date(ledger.data.file->count())), theme.text_muted);
    }
    return;
  }
  const auto& grid = ledger.grid;
  const auto period = applied_ ? iso(applied_->first) + " - " + iso(applied_->last) : "All dates";
  const auto rows = std::to_string(grid.row_count()) + " rows";
  list.fill_rounded_rect({{x + 14, y + 14}, {5, 17}}, theme.accent, BorderRadii::all(2));
  const bool wide = width >= 570;
  label(28, 13, width - (wide ? 270 : 40), rows + "    /    " + period, theme.text);
  if (wide && grid.selection()) {
    const auto id = grid.selection()->active.row;
    label(width - 226, 13, 214, "ID " + std::to_string(id) + "    /    " + iso(posting_date(id)),
          theme.text_muted);
  }
  ledger.paint_grid(list, theme);
  if (!grid.row_count()) label(20, 105, width - 40, "No records in this date range", theme.text_muted);
  if (height < 76) return;
  list.fill_rect({{x, y + height - 32}, {width, 32}}, theme.surface_alt);
  const auto status = ledger.status();
  label(14, height - 25, width - 28, status.empty()
      ? "F2  Edit     S  Sort ID     W / H  Resize     M  Move column     Ctrl+Z / Y  Undo / Redo     Session only"
      : status, theme.text_muted);
}

} // namespace lab::workbench
