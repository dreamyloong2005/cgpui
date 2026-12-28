#include "cgpui/markdown/editor.hpp"

#include <iostream>
#include <string>

#define CHECK(x) do { if (!(x)) { std::cerr << __LINE__ << ": " #x "\n"; return false; } } while (false)

namespace {
using namespace cgpui::markdown;
constexpr std::size_t budget = 16 * 1024 * 1024;

bool limits(bool bordered) {
  // The limit includes every physical break of the table, not the rest
  // of the document. The last column may need a space and a closing pipe.
  const std::string prefix = "# intro\n", suffix = "# end";
  const std::string edge = bordered ? "|" : "";
  const auto table = "A|B" + edge + "\r\n---|---" + edge + "\rx|";
  const auto growth = bordered ? 14u : 20u;
  const auto fill = budget - growth - table.size() - edge.size() - 1;
  const auto at = prefix.size() + 2;
  Editor editor;
  const auto& doc = editor.document();
  auto source = prefix + table + std::string(fill, 'x') + edge + "\n" + suffix;
  CHECK(editor.reset(source) && editor.select(at + 1, at));
  const auto tail = doc.blocks().back().id;
  CHECK(editor.insert_table_column() && editor.table_cell() && editor.table_cell()->column == 2);
  CHECK(doc.blocks().size() == 3 && doc.blocks()[1].kind == BlockKind::table);
  CHECK(doc.blocks()[1].end - doc.blocks()[1].begin == budget && doc.blocks().back().id == tail);
  CHECK(editor.remove_table_column() && editor.table_cell() && editor.table_cell()->column == 1);
  CHECK(editor.undo() && editor.undo() && doc.source() == source && editor.can_redo());
  CHECK(editor.anchor() == at + 1 && editor.head() == at);

  // One more byte would put the rebuilt table over the limit. Preserve
  // redo as well as the original selection and revision on failure.
  source.insert(source.size() - suffix.size() - 1, 1, ' ');
  CHECK(editor.reset(source) && editor.select(at + 1, at) && editor.replace("Y") && editor.undo());
  const auto revision = editor.revision();
  CHECK(!editor.insert_table_column() && editor.revision() == revision);
  CHECK(!editor.can_undo() && editor.can_redo() && doc.source() == source);
  CHECK(editor.anchor() == at + 1 && editor.head() == at && editor.redo() && doc.line(1).starts_with("A|Y"));

  source.insert(source.size() - suffix.size() - 1, growth, ' ');
  CHECK(editor.reset(source) && editor.select(at, at));
  CHECK(!editor.remove_table_column() && !editor.can_undo() && doc.source() == source);
  return true;
}

bool tall() {
  const std::string head = "# intro\nA|B\n---|---\n";
  std::string source = head;
  for (int i = 0; i < 100'000; ++i) source += i % 2 ? "a|b\r\n" : "|x|y|\n";
  source += "# tail";
  Editor editor;
  const auto& doc = editor.document();
  CHECK(editor.reset(source) && doc.blocks().size() == 3);
  const auto at = doc.line_start(50'003) + 1;
  CHECK(editor.select(at, at + 1) && editor.insert_table_column());
  CHECK(doc.parsed_blocks() == 1);
  CHECK(doc.line(50'003) == "|x|   |y|" && doc.line(100'002) == "a|   |b");
  CHECK(editor.table_cell() && editor.table_cell()->column == 1 && editor.remove_table_column());
  CHECK(doc.parsed_blocks() == 1 && doc.source() == source);
  CHECK(editor.undo() && doc.parsed_blocks() == 1 && editor.undo() && doc.source() == source);
  CHECK(editor.anchor() == at && editor.head() == at + 1 && !editor.can_undo());
  CHECK(editor.redo() && doc.parsed_blocks() == 1 && editor.redo() && doc.source() == source && !editor.can_redo());
  return true;
}
} // namespace

int main() { return tall() && limits(true) && limits(false) ? 0 : 1; }
