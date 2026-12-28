#include "cgpui/markdown/editor.hpp"

#include <iostream>
#include <string>
#include <string_view>

namespace {
using namespace cgpui::markdown;
using Text = std::string_view;

struct Row { Text prefix, suffix; };
struct Run { Text open, unit, close; };
struct Endings { Text first, last; };

constexpr Row rows[]{
    {"", ""}, {"  ###\t", " ###  "}, {"> > ", ""}, {"  - [X] ", ""},
    {"007. [x] ", ""}, {"> 42) [ ] ", ""}};
// Each survivor is a single grapheme, possibly escaped in the source.
constexpr Run runs[]{
    {"**", "👩🏽‍💻", "**"}, {"~~***", "e\u0301", "***~~"},
    {"[`", "港", "`](src/map.cpp)"}, {"[**", "\\|", "**](docs/a(b).md)"},
    {"~~[*", "🇨🇳", "*](目录/图)~~"}, {"``", "*", "``"}};
constexpr Endings endings[]{{"\r", "\n"}, {"\n", "\r\n"}, {"\r\n", "\r"}};

bool parsed(const Document& actual, Text source) {
  Document reference;
  if (actual.source() != source || !reference.reset(source) ||
      actual.line_count() != reference.line_count() || actual.blocks().size() != reference.blocks().size())
    return false;
  for (std::size_t row = 0; row < actual.line_count(); ++row)
    if (actual.line_start(row) != reference.line_start(row) || actual.line(row) != reference.line(row))
      return false;
  for (auto block : reference.blocks()) {
    const auto hit = actual.block_at(block.begin);
    if (!hit || !hit->id) return false;
    block.id = hit->id;
    if (block != *hit) return false;
  }
  return true;
}

bool replay(Row first, Row last, Run a, Run b, Endings br, Text middle, bool reverse) {
  // The selected source contains both structural edges. Restore the
  // original last marker, not a continuation of the first item.
  std::string prefix = "# before\r\n";
  prefix.append(first.prefix).append("L ").append(a.open).append(a.unit);
  std::string selected = "x";
  selected.append(a.close).append(" [drop](left)").append(first.suffix).append(br.first);
  selected.append(middle).append(last.prefix).append("**drop** ").append(b.open).append("y");
  std::string suffix(b.unit);
  suffix.append(b.close).append(" R").append(last.suffix).append(br.last).append("# after\n# sentinel");

  std::string bridge(a.close);
  bridge.append(first.suffix).append(br.first).append(last.prefix).append(b.open);
  const auto before = prefix + selected + suffix;
  const auto after = prefix + bridge + suffix;
  const auto left = prefix.size(), right = left + selected.size(), caret = left + bridge.size();
  const auto anchor = reverse ? right : left, head = reverse ? left : right;
  // Neither x nor y can be a delimiter, so no part of the replacement
  // shares a prefix or suffix with the removed source.
  const auto cost = selected.size() + bridge.size();
  Editor editor;
  const auto& doc = editor.document();
  if (!editor.reset(before) || !editor.select(anchor, head) || !editor.replace("draft") || !editor.undo())
    return false;
  const auto revision = editor.revision(), tail = doc.blocks().back().id;
  const auto state = [&](bool changed, unsigned edits) {
    return editor.revision() == revision + edits && editor.can_undo() == changed && editor.can_redo() != changed &&
           editor.anchor() == (changed ? caret : anchor) && editor.head() == (changed ? caret : head) &&
           (!edits || editor.history_bytes() == cost) && parsed(doc, changed ? after : before) &&
           doc.blocks().back().id == tail;
  };
  if (state(false, 0) && editor.break_visible() && state(true, 1) &&
      editor.move_visible(1) && editor.head() == caret + b.unit.size() && editor.move_visible(-1) &&
      state(true, 1) && editor.undo() && state(false, 2) && editor.redo() && state(true, 3)) return true;
  std::cerr << "selection=" << anchor << ':' << head << " before=[" << before << "]\nexpected=[" << after
            << "] caret=" << caret << " history=" << cost << "\nactual=[" << doc.source() << "] selection="
            << editor.anchor() << ':' << editor.head() << " history=" << editor.history_bytes() << '\n';
  return false;
}
} // namespace

int main() {
  std::size_t count = 0;
  for (auto first : rows)
    for (auto last : rows)
      for (auto a : runs)
        for (auto b : runs)
          for (auto br : endings)
            for (Text middle : {"", "\r\n", "mid [港](u)\n \t\r\nmore \u05d0\r"})
              for (bool reverse : {false, true}) {
                if (!replay(first, last, a, b, br, middle, reverse)) return 1;
                ++count;
              }
  std::cout << "visible lines=" << count << " forward=" << count / 2 << " reverse=" << count / 2 << '\n';
  return count == 23328 ? 0 : 2;
}
