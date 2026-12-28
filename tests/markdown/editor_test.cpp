#include "cgpui/markdown/editor.hpp"

#include <iostream>
#include <iterator>
#include <limits>
#include <string>

#define CHECK(...) do { if (!(__VA_ARGS__)) { std::cerr << __LINE__ << ": " #__VA_ARGS__ "\n"; return 1; } } while (false)

namespace {
using namespace cgpui::markdown;

bool reparses(const Document& doc) {
  Document fresh;
  if (!fresh.reset(doc.source()) || doc.blocks().size() != fresh.blocks().size()) return false;
  for (std::size_t i = 0; i < doc.blocks().size(); ++i) {
    const auto a = doc.blocks()[i], b = fresh.blocks()[i];
    if (a.kind != b.kind || a.begin != b.begin || a.end != b.end) return false;
  }
  return true;
}
} // namespace

int main() {
  Editor editor;
  const auto& doc = editor.document();
  CHECK(doc.source().empty() && !editor.can_undo() && !editor.can_redo());
  CHECK(!editor.backspace() && !editor.erase_forward() && !editor.move(1) && !editor.move(-1));
  CHECK(!editor.move(0) && !editor.move(2) && !editor.undo() && !editor.redo());
  CHECK(!editor.select(0, std::numeric_limits<std::size_t>::max()));

  // Repeated resets and deleting the last block may allocate no block IDs.
  const auto initial = editor.revision();
  CHECK(editor.reset("") && editor.revision() == initial + 1);
  CHECK(editor.reset("a") && editor.select(0, 1) && editor.replace("a"));
  CHECK(!editor.reset("\xff") && !editor.replace("\xff") && editor.revision() == initial + 2);
  CHECK(editor.backspace() && editor.revision() == initial + 3 && doc.source().empty());
  CHECK(editor.undo() && editor.revision() == initial + 4);
  CHECK(editor.redo() && editor.revision() == initial + 5);
  CHECK(!editor.redo() && editor.revision() == initial + 5);

  const std::string units[]{"中", "e\u0301", "👩🏾‍💻", "🇨🇳", "\r\n", "ש", "ל", "\n", "\r", "א"};
  std::string mixed;
  for (const auto& s : units) mixed += s;
  CHECK(editor.reset(mixed));
  std::size_t pos = 0;
  for (const auto& s : units) {
    for (std::size_t inner = 1; inner < s.size(); ++inner)
      CHECK(!editor.select(pos, pos + inner) && editor.anchor() == pos && editor.head() == pos);
    pos += s.size();
    CHECK(editor.move(1) && editor.anchor() == pos && editor.head() == pos);
  }
  for (auto it = std::rbegin(units); it != std::rend(units); ++it) {
    pos -= it->size();
    CHECK(editor.move(-1, true) && editor.anchor() == mixed.size() && editor.head() == pos);
  }
  CHECK(editor.move(1) && editor.head() == mixed.size() && editor.head() == editor.anchor());
  CHECK(editor.select(6, 0) && editor.replace("输入法"));
  CHECK(editor.head() == 9 && editor.anchor() == 9 && doc.source().starts_with("输入法"));
  CHECK(editor.undo() && doc.source() == mixed && editor.anchor() == 6 && editor.head() == 0);
  CHECK(!editor.replace("\xff") && !editor.reset("\xc0\x80") && editor.can_redo());
  CHECK(editor.redo() && editor.head() == 9 && editor.undo() && !editor.can_undo());
  CHECK(editor.replace(doc.source().substr(6)) && !editor.can_redo());
  CHECK(doc.source() == mixed.substr(6) + mixed.substr(6));

  CHECK(editor.reset("a\r\nb") && editor.select(3, 3) && editor.backspace());
  CHECK(doc.source() == "ab" && editor.head() == 1 && editor.undo() && editor.head() == 3);
  CHECK(editor.move(-1) && editor.head() == 1 && editor.erase_forward() && doc.source() == "ab");
  CHECK(editor.undo() && editor.head() == 1);
  CHECK(editor.reset("\rx\n") && editor.select(1, 2) && editor.replace(""));
  CHECK(doc.source() == "\r\n" && editor.head() == 2 && editor.undo() && doc.source() == "\rx\n");
  CHECK(editor.redo() && editor.head() == 2 && editor.backspace() && doc.source().empty());
  CHECK(editor.reset("a\n\u0301") && editor.select(1, 1) && editor.erase_forward());
  CHECK(editor.head() == 3 && doc.source() == "a\u0301" && !editor.select(1, 1));
  CHECK(editor.undo() && doc.source() == "a\n\u0301");

  // Joining clusters changes legal caret positions outside the inserted
  // bytes. Redo restores the snapped position, undo removes just the splice.
  CHECK(editor.reset("👩🏾💻") && editor.select(8, 8) && editor.replace("\u200d"));
  CHECK(editor.head() == 15 && doc.source() == "👩🏾‍💻" && editor.history_bytes() == 3);
  CHECK(editor.undo() && editor.head() == 8 && doc.source() == "👩🏾💻");
  CHECK(editor.redo() && editor.head() == 15 && editor.move(-1) && !editor.head());
  CHECK(editor.reset("🇨🇳") && editor.replace("🇺"));
  CHECK(editor.head() == 8 && !editor.select(4, 4) && editor.move(1) && editor.head() == 12);
  CHECK(editor.undo() && !editor.head() && editor.move(1) && editor.head() == 8);
  CHECK(editor.redo() && editor.head() == 8 && editor.erase_forward() && doc.source() == "🇺🇨");

  CHECK(editor.reset("e\u0301 easy **中文**\r\n中文"));
  CHECK(!editor.find("") && !editor.find("\n") && !editor.find("missing"));
  CHECK(editor.find("e") && editor.anchor() == 4 && editor.head() == 5);
  CHECK(editor.find("中文"));
  const auto first = editor.anchor();
  CHECK(editor.find("中文") && editor.anchor() > first && editor.find("中文") && editor.anchor() == first);
  CHECK(editor.select(editor.head(), editor.anchor()) && editor.toggle_marker("**"));
  CHECK(editor.anchor() > editor.head() && doc.source() == "e\u0301 easy 中文\r\n中文");
  CHECK(editor.toggle_marker("**") && doc.source() == "e\u0301 easy **中文**\r\n中文");
  CHECK(editor.undo() && editor.undo() && editor.head() == first && !editor.can_undo());
  CHECK(editor.select(0, doc.source().size()) && !editor.toggle_marker("`"));
  CHECK(editor.toggle_marker("~~") && doc.source() == "~~e\u0301 easy **中文**~~\r\n~~中文~~");
  CHECK(editor.undo() && !editor.can_undo() && doc.source() == "e\u0301 easy **中文**\r\n中文");
  CHECK(editor.reset("") && editor.toggle_marker("**") && doc.source() == "****");
  CHECK(editor.head() == 2 && editor.replace("中文") && doc.source() == "**中文**");
  CHECK(editor.select(0, doc.source().size()) && editor.toggle_marker("**") && doc.source() == "中文");
  CHECK(!editor.toggle_marker("bad") && editor.anchor() == 0 && editor.head() == 6);

  // A local replacement on a 10,000-block document must neither retain a
  // copy of the untouched source in history nor reparse the entire suffix.
  std::string large;
  for (int i = 0; i < 10'000; ++i) large += "# Line " + std::to_string(i) + "\r\n";
  CHECK(editor.reset(large) && doc.blocks().size() == 10'000 && !editor.history_bytes());
  const auto tail_id = doc.blocks().back().id;
  const auto from = doc.blocks()[5000].begin + 2;
  CHECK(editor.select(from, from + 4) && editor.replace("行"));
  CHECK(editor.history_bytes() == 7 && doc.parsed_blocks() < 5 && doc.blocks().back().id == tail_id);
  CHECK(reparses(doc) && editor.undo() && doc.source() == large && editor.history_bytes() == 7);
  CHECK(editor.select(doc.blocks()[4500].begin, doc.blocks()[5500].begin));
  CHECK(editor.replace("~~~cpp\r\ncode\r\n~~~\r\n") && reparses(doc));
  CHECK(doc.blocks()[4500].kind == BlockKind::fence && editor.undo() && doc.source() == large);
  CHECK(editor.redo() && reparses(doc) && editor.undo() && doc.source() == large);
  auto copy = large;
  copy[from] = 'X';
  CHECK(editor.select(0, large.size()) && editor.replace(copy) && editor.history_bytes() == 2);
  CHECK(editor.undo() && doc.source() == large && editor.head() == large.size());
  CHECK(editor.reset("字中间") && editor.select(0, doc.source().size()) && editor.replace("字书间"));
  CHECK(editor.history_bytes() == 6 && editor.undo() && doc.source() == "字中间");

  CHECK(editor.reset(""));
  for (int i = 0; i < 300; ++i) CHECK(editor.replace("x"));
  CHECK(editor.history_bytes() == 256);
  for (int i = 0; i < 256; ++i) CHECK(editor.undo());
  CHECK(!editor.can_undo() && editor.can_redo() && doc.source() == std::string(44, 'x'));
  CHECK(editor.redo() && editor.replace("中") && editor.history_bytes() == 4 && !editor.can_redo());
  return 0;
}
