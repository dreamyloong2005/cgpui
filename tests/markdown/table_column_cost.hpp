#pragma once

#include "cgpui/markdown/editor.hpp"
#include "model_cost.hpp"

#include <string>

namespace markdown_cost {

// Construct both reference documents independently of the column commands.
// Alternate bordered LF rows with borderless CRLF rows in the same table.
inline bool column_case(std::size_t rows, bool insert) {
  using namespace cgpui::markdown;
  std::string original = "# intro\nA|B|C\n:---|---|---:\r\n";
  std::string expected = insert ? "# intro\nA|B|   |C\n:---|---| --- |---:\r\n"
                                : "# intro\nA|C\n:---|---:\r\n";
  for (std::size_t i = 0; i < rows; ++i) {
    original += i % 2 ? "a|b|c\r\n" : "|x|y|z|\n";
    if (insert) expected += i % 2 ? "a|b|   |c\r\n" : "|x|y|   |z|\n";
    else expected += i % 2 ? "a|c\r\n" : "|x|z|\n";
  }
  original += "# tail";
  expected += "# tail";
  Document before, after;
  Editor editor;
  const auto& doc = editor.document();
  if (!before.reset(original) || !after.reset(expected) || !editor.reset(original) ||
      doc.blocks().size() != 3) return false;
  const auto first = doc.blocks().front().id, last = doc.blocks().back().id;
  const auto target = rows / 2, line = target + 3;
  const auto at = before.line_start(line) + 3, pos = after.line_start(line) + (insert ? 6 : 3);
  if (!editor.select(at + 1, at)) return false;
  std::size_t parsed = 0;
  auto id = doc.blocks()[1].id;
  const auto verify = [&](bool changed) {
    const auto& ref = changed ? after : before;
    if (doc.source() != ref.source() || doc.line_count() != rows + 4 ||
        doc.blocks().size() != 3 || doc.blocks().front().id != first || doc.blocks().back().id != last ||
        doc.blocks()[1].id == id || doc.blocks()[1].kind != BlockKind::table ||
        doc.blocks()[1].begin != ref.line_start(1) || doc.blocks()[1].end != ref.line_start(rows + 3) ||
        doc.blocks().back().begin != doc.blocks()[1].end || doc.blocks().back().end != ref.source().size() ||
        editor.can_undo() != changed || editor.can_redo() == changed ||
        editor.anchor() != (changed ? pos : at + 1) || editor.head() != (changed ? pos + !insert : at))
      return false;
    for (std::size_t i = 0; i < doc.line_count(); ++i)
      if (doc.line_start(i) != ref.line_start(i)) return false;
    id = doc.blocks()[1].id;
    parsed = std::max(parsed, doc.parsed_blocks());
    return true;
  };
  Samples replace{}, undo{}, redo{};
  for (std::size_t i = 0; i < warmup + rounds; ++i) {
    const auto measure = [&](Samples& times, auto operation, bool changed) {
      const auto start = Clock::now();
      const auto ok = (editor.*operation)();
      const auto stop = Clock::now();
      if (i >= warmup)
        times[i - warmup] = std::chrono::duration_cast<std::chrono::nanoseconds>(stop - start).count();
      return ok && verify(changed);
    };
    if (!measure(replace, insert ? &Editor::insert_table_column : &Editor::remove_table_column, true) ||
        !measure(undo, &Editor::undo, false) || !measure(redo, &Editor::redo, true) ||
        !editor.undo() || !verify(false)) return false;
  }
  std::cout << "table.cost scope=editor rows=" << rows << " row=" << target << " column=1 op="
            << (insert ? "insert" : "remove") << " warmup=" << warmup << " rounds=" << rounds
            << " max_parsed=" << parsed;
  report("replace", replace);
  report("undo", undo);
  report("redo", redo);
  std::cout << " source=restored\n";
  return true;
}

inline int columns() {
  for (std::size_t rows : {10'000u, 100'000u})
    for (bool insert : {false, true})
      if (!column_case(rows, insert)) {
        std::cerr << "table.cost failed rows=" << rows << " column=1 insert=" << insert << '\n';
        return 1;
      }
  return 0;
}

} // namespace markdown_cost
