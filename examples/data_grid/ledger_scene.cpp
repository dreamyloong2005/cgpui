#include "ledger_scene.hpp"

#include "cgpui/ui/runtime_context.hpp"
#include "cgpui/ui/window_runtime.hpp"

#include <algorithm>
#include <chrono>

namespace lab::grid {
using namespace cgpui;
namespace {

bool status_cell(PaintList& list, const GridCell& cell, const WorkbenchTheme& theme) {
  if (cell.key.column != 4 || cell.bounds.size.width < 90 ||
      (cell.text != "New" && cell.text != "Active" && cell.text != "Review")) return false;
  const bool active = cell.text == "Active";
  const auto x = cell.bounds.origin.x + 9;
  const auto y = cell.bounds.origin.y + cell.bounds.size.height / 2;
  list.fill_rounded_rect({{x, y - 10}, {69, 20}}, active ? theme.accent : theme.hover,
                         BorderRadii::all(10));
  list.fill_text({{x + 12, y - 8}, {55, 17}}, active ? theme.accent_text : theme.text,
                 cell.text, theme.font, 12);
  return true;
}

} // namespace

LedgerScene::LedgerScene(const std::filesystem::path& path)
    : data(path), grid(data, {.row_height = 32, .frozen_columns = 1}, {.sort_by = 1}) {
  grid.select({0, 1});
  grid.set_cell_painter(status_cell);
}

AnyElement LedgerScene::render(ViewContext& cx) {
  theme_ = workbench_theme(cx.runtime.system_appearance());
  if (first_ && !embedded_) tasks_ = cx.create_task_group();
  WidgetTreeBuilder builder(cx);
  append(cx, builder, {{0, 56}, {cx.viewport_size.width, std::max(0.0F, cx.viewport_size.height - 90)}},
         first_);
  builder.install(cx);
  first_ = false;
  sync(cx);
  return {};
}

void LedgerScene::append(const ViewContext& cx, WidgetTreeBuilder& builder, Rect bounds, bool focus) {
  const auto start = std::chrono::steady_clock::now();
  ready = grid.layout(bounds);
  layout_ms = std::chrono::duration<double, std::milli>(std::chrono::steady_clock::now() - start).count();
  if (!ready || !grid.metrics().resident_cells) data.pages.reset();
  else pump(cx);
  grid.append_elements(builder, builder.root(), focus);
}

void LedgerScene::sync(const ViewContext& cx) {
  if (editor_) {
    const auto selection = grid.selection();
    const auto pos = grid.active();
    const auto rect = pos ? grid.cell_rect(*pos) : std::nullopt;
    // Resizing can change the visible column projection and queue a new
    // page for the very same cell. Its original value is already pinned in
    // before_; only an actual eviction, key change or failed read ends it.
    if (rect && selection && selection->active == editor_->key() &&
        (data.pages.lookup(editor_->key()) || (data.pages.pending() && !data.pages.failed())))
      editor_->layout(*rect, cx);
    else dismiss(cx);
  }
}

std::string_view LedgerScene::status() const {
  if (!ready) return "Viewport unavailable";
  if (data.pages.failed()) return "Read error - R to retry";
  if (saving_) return "Applying changes...";
  if (editor_) return editor_->composing() ? "Composing" : "Editing";
  if (data.pages.pending()) return "Loading...";
  return status_;
}

void LedgerScene::paint_grid(PaintList& list, const WorkbenchTheme& theme) {
  grid.paint(list, theme);
  if (editor_) editor_->paint(list, theme);
}

void LedgerScene::paint(PaintList& list, Size size) {
  const auto& t = theme_;
  list.fill_rect({{}, size}, t.surface);
  list.fill_rounded_rect({{18, 16}, {5, 24}}, t.accent, BorderRadii::all(2));
  list.fill_text({{35, 14}, {150, 28}}, t.text, "Ledger", t.font, 19);
  const auto summary = std::to_string(grid.row_count()) +
      (grid.query().filter.empty() ? " rows" : " even IDs") + "   /   Session edits only";
  if (size.width > 680)
    list.fill_text({{142, 19}, {300, 22}}, t.text_muted, summary, t.font, 13);
  list.fill_text({{std::max(128.0F, size.width - 242), 19}, {232, 22}}, t.text, status(), t.font, 13);
  paint_grid(list, t);
  const auto y = size.height - 34;
  list.fill_rect({{0, y}, {size.width, 34}}, t.surface_alt);
  list.fill_text({{16, y + 8}, {size.width, 22}}, t.text_muted, editor_ ?
      "Enter   Apply      Esc   Cancel      Changes are not written to disk" :
      "F2   Edit     Ctrl+C / V   Copy / Paste     Ctrl+Z / Y   Undo / Redo     F   Filter     S   Sort Record ID"
      "     W / H   Resize     M   Move column     Shift   Reverse",
      t.font, 12);
}

} // namespace lab::grid
