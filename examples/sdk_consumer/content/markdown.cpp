#include "notes.hpp"

#include "cgpui/markdown/editor.hpp"

#include <iostream>

int main() {
  using namespace cgpui::markdown;
  Editor editor;
  const auto original = demo::notes();
  const auto& doc = editor.document();
  if (!editor.reset(original) || doc.blocks().size() != 10'000) return 1;
  const auto target = doc.blocks()[5000];
  const auto suffix = doc.blocks()[5002];
  if (!editor.select(target.begin, target.begin) || !editor.replace("## ")) return 2;
  auto updated = original;
  updated.insert(target.begin, "## ");
  if (doc.parsed_blocks() > 3 || !demo::matches(doc, updated) ||
      doc.blocks()[5000].kind != BlockKind::heading || doc.blocks()[5000].id == target.id ||
      doc.blocks()[5002].id != suffix.id || doc.blocks()[5002].begin != suffix.begin + 3)
    return 3;
  if (!editor.undo() || editor.can_undo() || editor.head() != target.begin ||
      !demo::matches(doc, original) || doc.blocks()[5002].id != suffix.id) return 4;
  if (!editor.redo() || editor.can_redo() || editor.head() != target.begin + 3 ||
      !demo::matches(doc, updated) || doc.blocks()[5002].id != suffix.id) return 5;
  // A decomposed accent, CRLF and an indicator pair. Test the actual
  // linked cursor walker, without using any UI API in the consumer.
  if (!editor.reset("e\xcc\x81\r\n\xf0\x9f\x87\xa6\xf0\x9f\x87\xa7") ||
      editor.select(1, 1) || editor.select(9, 9) ||
      !editor.move(1) || editor.head() != 3 || !editor.move(1) || editor.head() != 5 ||
      !editor.move(1) || editor.head() != 13 || !editor.move(-1) || editor.head() != 5) return 6;
  std::cout << "sdk_markdown_consumer: 10000 blocks, incremental edit, history and graphemes verified\n";
  return 0;
}
