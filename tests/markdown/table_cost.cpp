// Measure model edits only. Selection setup, assertions and I/O are untimed.
#include "cgpui/markdown/editor.hpp"
#include "model_cost.hpp"
#include "table_column_cost.hpp"

#include <string>

namespace {
using namespace cgpui::markdown;
using namespace markdown_cost;

bool run(std::size_t rows, std::size_t target, bool grow, bool structural) {
  constexpr std::string_view body = "| x | y |\r\n";
  std::string source = "# intro\n| A | B |\r\n| --- | --- |\r\n";
  for (std::size_t i = 0; i < rows; ++i)
    source += structural && i == target ? "| t | y |\r\n" : body;
  source += "# tail";
  Editor editor;
  const auto& doc = editor.document();
  if (!editor.reset(source) || doc.blocks().size() != 3 || doc.blocks()[1].kind != BlockKind::table)
    return false;
  const auto first = doc.blocks().front().id, last = doc.blocks().back().id;
  const auto line = target + 3, at = doc.line_start(line) + 2;
  const auto text = grow ? "海" : "z";
  const auto count = !structural ? rows : grow ? rows + 1 : rows - 1;
  const auto bytes = !structural ? source.size() + (grow ? 2 : 0) :
                     grow ? source.size() + body.size() : source.size() - body.size();
  const auto valid = [&](std::size_t n, std::size_t size, std::uint64_t old_id) {
    return doc.source().size() == size && doc.line_count() == n + 4 &&
           doc.blocks().size() == 3 && doc.blocks().front().id == first && doc.blocks().back().id == last &&
           doc.blocks()[1].id != old_id && doc.blocks()[1].kind == BlockKind::table &&
           doc.blocks()[1].begin == doc.line_start(1) && doc.blocks()[1].end == doc.line_start(n + 3) &&
           doc.blocks().back().begin == size - 6 && doc.line(n + 3) == "# tail";
  };
  const auto row_edit = [&] {
    // Insertion puts the caret in the new blank row. Removal selects the
    // next row's first field, or the previous one when removing the last.
    const auto selected = grow ? line + 1 : std::min(line, count + 2);
    const auto pos = grow ? at + body.size() : selected == line ? at : at - body.size();
    return doc.line(selected) == (grow ? "|   |   |" : "| x | y |") &&
           (!grow || doc.line(line) == "| t | y |") &&
           editor.anchor() == pos && editor.head() == pos + !grow;
  };
  Samples replace{}, undo{};
  std::size_t parsed = 0;
  for (std::size_t i = 0; i < warmup + rounds; ++i) {
    if (!editor.select(at, at + 1)) return false;
    const auto before = doc.blocks()[1].id;
    const auto start = Clock::now();
    const bool ok = structural ? (grow ? editor.insert_table_row() : editor.remove_table_row())
                               : editor.replace(text);
    const auto edited = Clock::now();
    if (!ok || !valid(count, bytes, before)) return false;
    if (structural ? !row_edit() : doc.line(line) != (grow ? "| 海 | y |" : "| z | y |")) return false;
    parsed = std::max(parsed, doc.parsed_blocks());
    const auto changed = doc.blocks()[1].id;
    const auto reverse = Clock::now();
    if (!editor.undo()) return false;
    const auto restored = Clock::now();
    if (!valid(rows, source.size(), changed) || doc.line(line) != (structural ? "| t | y |" : "| x | y |") ||
        editor.anchor() != at || editor.head() != at + 1)
      return false;
    parsed = std::max(parsed, doc.parsed_blocks());
    if (i >= warmup) {
      replace[i - warmup] = std::chrono::duration_cast<std::chrono::nanoseconds>(edited - start).count();
      undo[i - warmup] = std::chrono::duration_cast<std::chrono::nanoseconds>(restored - reverse).count();
    }
  }
  if (doc.source() != source) return false;
  std::cout << "table.cost scope=editor rows=" << rows << " row=" << target << " grow=" << grow;
  if (structural) std::cout << " op=" << (grow ? "insert" : "remove");
  std::cout << " warmup=" << warmup << " rounds=" << rounds << " max_parsed=" << parsed;
  report("replace", replace);
  report("undo", undo);
  std::cout << " source=restored\n";
  return true;
}
} // namespace

int main(int argc, char** argv) {
  if (argc == 2 && std::string_view(argv[1]) == "--columns") return markdown_cost::columns();
  const bool structural = argc == 2 && std::string_view(argv[1]) == "--rows";
  if (argc != 1 && !structural) return 2;
  for (std::size_t rows : {10'000u, 100'000u})
    for (auto target : {rows / 2, rows - 1})
      for (bool grow : {false, true})
        if (!run(rows, target, grow, structural)) {
          std::cerr << "table.cost failed rows=" << rows << " row=" << target << " grow=" << grow << '\n';
          return 1;
        }
}
