#include "cgpui/markdown/editor.hpp"

#include <chrono>
#include <iostream>
#include <string>
#include <string_view>

#define CHECK(x) do { if (!(x)) { std::cerr << __LINE__ << ": " #x "\n"; return false; } } while (false)

namespace {
using namespace cgpui::markdown;
using Clock = std::chrono::steady_clock;

// The second joiner is consumed by the first, leaving a real boundary
// before every pipe. With a 247-byte stride, most 3840-byte lookbacks
// land deep in a regional-indicator run, with no cheap local restart.
std::string field(std::string_view indicator) {
  std::string value;
  for (int i = 0; i < 60; ++i) value += indicator;
  return value + "\u200d\u200d";
}

auto micros(Clock::time_point start, Clock::time_point stop) {
  return std::chrono::duration_cast<std::chrono::microseconds>(stop - start).count();
}

bool run(std::size_t columns) {
  const auto a = field("🇦"), b = field("🇧");
  CHECK(a.size() == 246 && b.size() == 246);
  std::string row = "|", changed = "|", rule = "|", tsv, replacement;
  for (std::size_t i = 0; i < columns; ++i) {
    row += a + "|";
    changed += b + "|";
    rule += "---|";
    if (i) {
      tsv += '\t';
      replacement += '\t';
    }
    tsv += a;
    replacement += b;
  }
  const auto source = row + "\r\n" + rule;
  const auto last = row.size() - 1;
  const auto begin = last - a.size();
  const TableRange range{0, 0, 0, 0, columns - 1};
  Editor editor;
  const auto& doc = editor.document();
  CHECK(editor.reset(source));
  const auto start = Clock::now();
  const bool selected = editor.select_table_range(last);
  const auto selection = Clock::now();
  const auto copied = editor.copy_table_range();
  const auto copy = Clock::now();
  const bool pasted = editor.paste_table_range(replacement);
  const auto paste = Clock::now();
  CHECK(selected && copied == tsv && pasted);
  CHECK(doc.source() == changed + "\r\n" + rule && editor.table_range() == range);
  CHECK(editor.anchor() == begin && editor.head() == last);
  CHECK(editor.undo() && doc.source() == source && editor.table_range() == range);

  // End the gesture inside the last indicator pair. Then paste an
  // otherwise valid row whose last joiner would consume the closing pipe.
  const auto revision = editor.revision();
  CHECK(!editor.select_table_range(begin + 4));
  constexpr std::string_view joiner = "\u200d";
  replacement.resize(replacement.size() - joiner.size());
  CHECK(!editor.paste_table_range(replacement));
  CHECK(editor.revision() == revision && editor.anchor() == begin && editor.head() == last);
  CHECK(doc.source() == source && editor.table_range() == range && !editor.can_undo());
  CHECK(editor.redo() && doc.line(0) == changed && editor.table_range() == range);
  CHECK(editor.undo() && doc.source() == source);

  // A valid pointer target is not enough: the far end of the last
  // field must also be valid when selecting in reverse.
  auto invalid = source;
  invalid.erase(last - joiner.size(), joiner.size());
  CHECK(editor.reset(invalid) && editor.select(begin, begin));
  CHECK(!editor.select_table_range(0) && !editor.table_range());
  CHECK(editor.anchor() == begin && editor.head() == begin && doc.source() == invalid);
  std::cout << "table.range columns=" << columns << " row_bytes=" << row.size()
            << " select_us=" << micros(start, selection) << " copy_us=" << micros(selection, copy)
            << " paste_us=" << micros(copy, paste) << " boundaries=verified\n";
  return true;
}
} // namespace

int main(int argc, char** argv) {
  const bool large = argc == 2 && std::string_view(argv[1]) == "--large";
  if (argc != 1 && !large) return 2;
  const auto columns = large ? 4096u : 256u;
  return run(columns / 2) && run(columns) ? 0 : 1;
}
