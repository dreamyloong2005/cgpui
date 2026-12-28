#include "ledger_scene.hpp"

#include "cgpui/data_grid/tsv.hpp"
#include "cgpui/ui/runtime_context.hpp"
#include "cgpui/ui/window_runtime.hpp"

#include <algorithm>

namespace lab::grid {
using namespace cgpui;

void LedgerScene::transfer(bool inserting, const ViewContext& cx) {
  if (transfer_ != Transfer::idle) return;
  struct Reset {
    Transfer& state;
    ~Reset() { state = Transfer::idle; }
  } reset{transfer_};
  transfer_ = Transfer::active;
  if (inserting) paste(cx);
  else copy(cx);
}

void LedgerScene::copy(const ViewContext& cx) {
  status_ = "Select a loaded range";
  if (!grid.selection() || !grid.active()) return;
  const auto a = grid.position_of(grid.selection()->anchor);
  const auto b = *grid.active();
  if (!a) return;
  const auto top = std::min(a->row, b.row);
  const auto left = std::min(a->column, b.column);
  GridTsv block{std::max(a->row, b.row) - top + 1, std::max(a->column, b.column) - left + 1};
  if (block.rows > grid.metrics().visible_rows || block.columns > grid.metrics().visible_columns) return;
  for (std::size_t r = 0; r < block.rows; ++r) {
    for (std::size_t c = 0; c < block.columns; ++c) {
      const GridPosition pos{top + r, left + c};
      const auto key = grid.key_at(pos);
      const auto cell = grid.cell_text(pos);
      if (!key || !cell || !data.pages.lookup(*key)) return;
      block.cells.emplace_back(*cell);
    }
  }
  auto text = encode_grid_tsv(block);
  status_ = text && cx.runtime.write_clipboard_text(*text) ? "Copied" : "Copy failed";
}

void LedgerScene::paste(const ViewContext& cx) {
  status_ = "Invalid TSV or range";
  const auto start = grid.active();
  const auto selection = grid.selection();
  if (!start || !selection) return;
  const auto query = grid.query();
  // The ledger has five columns. Preserve the projected business keys,
  // including columns to the right that a multi-cell paste could reach.
  std::vector<GridKey> columns;
  for (auto c = start->column; c < grid.column_count(); ++c) {
    const auto key = grid.key_at({start->row, c});
    if (!key) return;
    columns.push_back(*key);
  }
  const auto input = cx.runtime.read_clipboard_text();
  const auto current = grid.selection();
  if (!input || transfer_ != Transfer::active || editor_ || saving_ || !ready ||
      query != grid.query() || !current || selection->active != current->active ||
      selection->anchor != current->anchor || grid.column_count() != start->column + columns.size())
    return;
  const auto* record = cx.runtime.window_runtime_record(cx.window_runtime_id);
  if (!record || !record->active) return;
  const auto live = cx.window_runtime_id == cx.runtime.root_window_runtime_id()
                        ? cx.runtime.input_state() : record->input;
  if (live.focused != cx.input.focused ||
      live.keyboard_focus_element_owner != cx.input.keyboard_focus_element_owner) return;
  for (std::size_t c = 0; c < columns.size(); ++c)
    if (grid.key_at({start->row, start->column + c}) != columns[c]) return;
  auto block = decode_grid_tsv(*input, grid.metrics().resident_cells);
  if (!block || start->row >= grid.row_count() || block->columns > columns.size() ||
      block->rows > grid.row_count() - start->row) return;
  std::vector<GridEdit> edits;
  for (std::size_t r = 0; r < block->rows; ++r) {
    for (std::size_t c = 0; c < block->columns; ++c) {
      const GridPosition pos{start->row + r, start->column + c};
      const auto key = grid.key_at(pos);
      if (!key || !grid.cell_rect(pos)) return;
      if (!grid.editable(*key)) {
        status_ = "Read-only column";
        return;
      }
      auto old = data.loaded(*key);
      auto& text = block->cells[r * block->columns + c];
      if (!old || text.size() > 65'536 ||
          std::ranges::any_of(text, [](unsigned char ch) { return ch < 32 || ch == 127; })) return;
      edits.push_back({*key, std::move(*old), std::move(text)});
    }
  }
  submit(Action::edit, std::move(edits), cx);
}

} // namespace lab::grid
