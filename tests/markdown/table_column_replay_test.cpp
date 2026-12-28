#include "cgpui/markdown/editor.hpp"

#include <algorithm>
#include <iostream>
#include <iterator>
#include <string>
#include <string_view>
#include <vector>

#define CHECK(x) do { if (!(x)) { std::cerr << __LINE__ << ": " #x "\n"; return false; } } while (false)

namespace {
using namespace cgpui::markdown;
using View = std::string_view;

bool matches(const Document& doc, View text) {
  Document fresh;
  CHECK(doc.source() == text && fresh.reset(text));
  CHECK(doc.blocks().size() == fresh.blocks().size() && doc.line_count() == fresh.line_count());
  for (std::size_t i = 0; i < doc.blocks().size(); ++i) {
    const auto a = doc.blocks()[i], b = fresh.blocks()[i];
    CHECK(a.id && a.kind == b.kind && a.begin == b.begin && a.end == b.end);
    CHECK(doc.block_at(b.begin) == a && doc.block_at(b.end - 1) == a);
  }
  for (std::size_t i = 0; i < doc.line_count(); ++i) {
    CHECK(doc.line(i) == fresh.line(i) && doc.line_start(i) == fresh.line_start(i));
    const auto begin = fresh.line_start(i);
    CHECK(doc.line_at(begin) == i && (!begin || doc.line_at(begin - 1) == i - 1));
  }
  return !doc.block_at(text.size());
}

bool replay(const std::string& text, std::size_t start, std::size_t at, bool insert,
            std::size_t width, bool blocked) {
  Editor e;
  const auto& doc = e.document();
  CHECK(e.reset(text) && e.select(at + 1, at));
  const auto table = doc.block_at(start);
  CHECK(table && table->begin == start && table->kind == BlockKind::table && e.table_cell());
  const auto old = e.table_cell();
  const std::vector<Block> original(doc.blocks().begin(), doc.blocks().end());
  if (!(insert ? e.insert_table_column() : e.remove_table_column())) {
    CHECK(blocked && !e.can_undo() && e.anchor() == at + 1 && e.head() == at);
    CHECK(doc.source() == text && std::ranges::equal(doc.blocks(), original));
    return true;
  }
  CHECK(!blocked);
  const auto selected = e.table_cell();
  CHECK(selected && selected->begin == e.anchor() && selected->end == e.head());
  const auto target = insert ? old->column + 1 : std::min(old->column, width - 2);
  CHECK(selected->row == old->row && selected->column == target);
  const std::string changed(doc.source());
  CHECK(doc.parsed_blocks() == 1 && changed != text && matches(doc, changed));
  CHECK(doc.blocks().size() == original.size());
  for (std::size_t i = 0; i < original.size(); ++i)
    CHECK((doc.blocks()[i].id != original[i].id) == (original[i].id == table->id));

  // Ordinary input is not a trusted column splice. Change the kind of
  // the edited block, then let undo re-create a table with a new ID.
  const auto fenced = std::string(changed).insert(start, "~~~\r\n");
  CHECK(e.select(start, start) && e.replace("~~~\r\n") && matches(doc, fenced));
  CHECK(doc.block_at(start)->kind == BlockKind::fence);
  CHECK(e.undo() && matches(doc, changed) && doc.block_at(start)->kind == BlockKind::table);
  CHECK(e.undo() && doc.parsed_blocks() == 1 && matches(doc, text));
  CHECK(!e.can_undo() && e.anchor() == at + 1 && e.head() == at && e.table_cell() == old);
  CHECK(e.redo() && doc.parsed_blocks() == 1 && matches(doc, changed) && e.table_cell() == selected);
  CHECK(e.redo() && matches(doc, fenced) && !e.can_redo());
  return true;
}

bool exercise(const std::string& text, std::size_t start, std::size_t active,
              std::size_t width, unsigned no_delete, std::size_t& rejected) {
  for (std::size_t col = 0; col < width; ++col) {
    for (bool insert : {true, false}) {
      const bool blocked = !insert && (no_delete & (1u << col));
      if (!replay(text, start, active + col * 2, insert, width, blocked)) {
        std::cerr << "column=" << col << " insert=" << insert << " source=[" << text << "]\n";
        return false;
      }
      if (blocked) ++rejected;
    }
  }
  return true;
}
} // namespace

int main() {
  constexpr View before[]{"", "# Intro\r", "note\nx|y\r\n", "|p|\n", "x|y|z\r",
                          "- root\n    - |x\n", "- root\r\n   - |x\n", "~~~\nfoo|bar\n~~~\r"};
  constexpr View after[]{"", "\n", "\r\n# tail", "\r\n\r\n- root\n    - child",
                         "\n~~~md\r\n---|---\r~~~", "\rnote\nx|y\n---|---\na|b"};
  constexpr View lines[]{
      "a|b|c", "|A|B|C", "A|B|C|", "  | 甲 | e\u0301 | 👩🏾‍💻 |\t", "||b||", "    - |B|C",
      "a\\|b|c\\\\|d\\", "x\u200d|🇦|🇧", "  ```|a`|b", "drop|---|---", "---|drop|---", "---|---|drop"};
  constexpr View rules[]{"---|---|---", "| :--- | ---: | :---: |", "  ---|---|---|\t"};
  constexpr View eol[]{"\r", "\n", "\r\n"};
  std::size_t cases = 0, rejected = 0;
  for (const auto prefix : before) {
    for (const auto header : lines) {
      for (const auto body : lines) {
        const auto k = cases++;
        std::string text(prefix);
        text.append(header).append(eol[k % 3]).append(rules[(k / 3) % 3]);
        text.append(eol[(k + 1) % 3]).append(body).append(eol[(k + 2) % 3]);
        const auto at = text.size();
        text.append("u|v|w").append(after[k % std::size(after)]);
        // Only the middle column contains the extra backtick guarding
        // a fence. In two contexts, removing "drop" promotes a previous
        // two-field paragraph or a deeply indented list into a header.
        unsigned mask = header == lines[8] || body == lines[8] ? 2u : 0u;
        if (prefix == before[2] || prefix == before[5]) {
          for (unsigned i = 0; i < 3; ++i)
            if (header == lines[9 + i]) mask |= 1u << i;
        }
        if (!exercise(text, prefix.size(), at, 3, mask, rejected)) return 1;
      }
    }
    // No body: selection is in the header and the last edit may reach
    // EOF. Exercise both the 2 -> 1 and the 1 -> 2 column transitions.
    for (const auto suffix : after) {
      for (const auto width : {1u, 2u}) {
        std::string text(prefix);
        text.append(width == 1 ? "u|\r\n|---" : "u|v\r\n---|---").append(suffix);
        if (!exercise(text, prefix.size(), prefix.size(), width, width == 1 ? 1 : 0, rejected)) return 1;
      }
    }
  }
  const auto total = 6 * (cases + std::size(before) * std::size(after));
  std::cout << "column.replay cases=" << total << " rejected=" << rejected << '\n';
  return 0;
}
