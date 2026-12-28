#include "document_internal.hpp"

namespace cgpui::markdown::detail {

// Structural edits need the original break. Keep this out of the line
// index object linked by plain document readers and headless editors.
std::string_view line_ending(const Document& doc, std::size_t row) {
  if (row + 1 == doc.line_count()) {
    if (!row) return "\n";
    --row;
  }
  const auto end = doc.line_start(row) + doc.line(row).size();
  return doc.source().substr(end, doc.line_start(row + 1) - end);
}

} // namespace cgpui::markdown::detail
