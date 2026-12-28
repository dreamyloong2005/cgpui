#include "editor_internal.hpp"
#include "table_internal.hpp"

#include <algorithm>

namespace cgpui::markdown {

bool Editor::insert_table_row() {
  const auto& doc = document();
  const auto table = detail::table_location(doc, head());
  if (!table) return false;
  const auto header = table->first;
  const auto columns = detail::table_columns(doc.line(header + 1));
  const auto row = std::max(header + 1, table->line);
  const auto insert = doc.line_start(row) + doc.line(row).size();
  // Reuse the break at the insertion site, even in mixed-EOL tables.
  // Only an unterminated last row needs to borrow the header's style.
  const auto style = insert == doc.source().size() ? header : row;
  const auto newline = doc.line_start(style) + doc.line(style).size();
  std::string line(doc.source().substr(newline, doc.line_start(style + 1) - newline));
  const auto cursor = insert + line.size() + 2;
  line += '|';
  for (std::size_t i = 0; i < columns; ++i) line += "   |";
  return state_->commit(insert, insert, line, {cursor, cursor});
}

} // namespace cgpui::markdown
