#include "cgpui/markdown/editor.hpp"

#include <algorithm>
#include <iostream>
#include <string>
#include <string_view>
#include <vector>

#define CHECK(x) do { if (!(x)) { std::cerr << __LINE__ << ": " #x "\n"; return false; } } while (false)

namespace {
using namespace cgpui::markdown;

enum class Edit { drop, paste };

bool apply(Editor& editor, Edit edit) {
  return edit == Edit::drop ? editor.remove_table_column() : editor.paste_table_range("---");
}

bool rejected(const std::string& source, Edit edit, std::size_t line,
              std::string_view unsafe, BlockKind from, BlockKind to) {
  // Check the fixture itself with full parsing. A previously untouched
  // row would change its role, not just the widths of the other fields.
  Document candidate;
  CHECK(candidate.reset(unsafe));
  const auto changed = candidate.block_at(candidate.line_start(line));
  CHECK(changed && changed->kind == to && changed->begin == candidate.line_start(line));

  // Leave entries on both sides of the history cursor. The command must
  // reject before commit, not commit and immediately undo the edit.
  Editor editor;
  const auto& doc = editor.document();
  const auto head = source.find("Drop");
  CHECK(head != source.npos && editor.reset(source + "!"));
  CHECK(editor.select(source.size(), source.size() + 1) && editor.replace(""));
  CHECK(editor.select(head + 4, head) && editor.replace("again") && editor.undo());
  CHECK(editor.anchor() == head + 4 && editor.head() == head);
  const auto before = doc.block_at(doc.line_start(line));
  CHECK(before && before->kind == from);
  const auto focus = editor.table_cell();
  CHECK(focus && focus->begin == head && focus->end == head + 4);
  const auto revision = editor.revision();
  const auto bytes = editor.history_bytes();
  const std::vector<Block> blocks(doc.blocks().begin(), doc.blocks().end());
  if (apply(editor, edit)) {
    std::cerr << "Unexpected structural change:\n" << doc.source() << '\n';
    return false;
  }
  CHECK(doc.source() == source && std::ranges::equal(doc.blocks(), blocks));
  CHECK(editor.revision() == revision && editor.history_bytes() == bytes);
  CHECK(editor.anchor() == head + 4 && editor.head() == head && !editor.table_range());
  CHECK(editor.table_cell() == focus && editor.can_undo() && editor.can_redo());
  CHECK(editor.redo() && doc.source() == std::string(source).replace(head, 4, "again"));
  CHECK(!editor.can_redo() && editor.undo() && doc.source() == source);
  CHECK(editor.undo() && doc.source() == source + "!" && !editor.can_undo());
  return true;
}

bool allowed(std::string_view source, Edit edit, std::string_view expected, std::string_view selected) {
  Editor editor;
  const auto& doc = editor.document();
  const auto at = source.find("Drop");
  CHECK(at != source.npos && editor.reset(source) && editor.select(at + 4, at));
  const auto table = doc.block_at(at);
  CHECK(table && table->kind == BlockKind::table);
  const std::vector<Block> blocks(doc.blocks().begin(), doc.blocks().end());
  CHECK(apply(editor, edit) && doc.source() == expected && doc.blocks().size() == blocks.size());
  const auto active = editor.table_cell();
  CHECK(active && active->begin == editor.anchor() && active->end == editor.head());
  CHECK(doc.source().substr(active->begin, active->end - active->begin) == selected);
  for (std::size_t i = 0; i < blocks.size(); ++i) {
    CHECK(doc.blocks()[i].kind == blocks[i].kind);
    CHECK((doc.blocks()[i].id != blocks[i].id) == (blocks[i].id == table->id));
  }
  CHECK(editor.undo() && doc.source() == source && !editor.can_undo());
  CHECK(editor.anchor() == at + 4 && editor.head() == at && !editor.table_range());
  CHECK(editor.redo() && doc.source() == expected && editor.table_cell() == active);
  return true;
}
} // namespace

int main() {
  using enum BlockKind;
  // A backtick outside the opening run suppresses a fence. Removing
  // its column can open one in the header or in a non-active body row.
  bool ok = rejected("```|a`|b\n---|---|---\nx|Drop|z", Edit::drop, 0,
                     "```|b\n---|---\nx|z", table, fence);
  ok &= rejected("A|B|C\r\n---|---|---\rx|Drop|z\n   ```|a`|b\r\n# end", Edit::drop, 3,
                 "A|C\r\n---|---\rx|z\n   ```|b\r\n# end", table, fence);
  ok &= allowed("A|B|C\n---|---|---\nx|Drop|z\n```|a`|b`\n# end", Edit::drop,
                "A|C\n---|---\nx|z\n```|b`\n# end", "z");

  // A deep item after a list is a list block, but table recognition
  // takes priority when the following line becomes a matching rule.
  ok &= rejected("- root\n    - |X\nDrop|---|---\n---|---|---\nx|y|z", Edit::drop, 1,
                 "- root\n    - |X\n|---|---\n|---|---\n|y|z", list, table);
  ok &= rejected("- root\n    - |X\nDrop|---\n---|---\nx|y", Edit::paste, 1,
                 "- root\n    - |X\n---|---\n---|---\nx|y", list, table);
  // At three spaces the marker is unconditionally a list; at four
  // spaces a different number of fields cannot steal the header.
  ok &= allowed("- root\n   - |X\nDrop|---|---\n---|---|---\nx|y|z", Edit::drop,
                "- root\n   - |X\n|---|---\n|---|---\n|y|z", "---");
  ok &= allowed("- root\n    - |X|Y\nDrop|---\n---|---\nx|y", Edit::paste,
                "- root\n    - |X|Y\n---|---\n---|---\nx|y", "---");
  return ok ? 0 : 1;
}
