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
// Each unit is one visible grapheme. Its spelling in the document may
// include an escape, or punctuation that is literal only inside code.
constexpr Run runs[]{
    {"**", "👩🏽‍💻", "**"}, {"~~***", "e\u0301", "***~~"},
    {"[`", "港", "`](src/map.cpp)"}, {"[**", "\\|", "**](docs/a(b).md)"},
    {"~~[*", "🇨🇳", "*](目录/图)~~"}, {"``", "*", "``"}};
constexpr Endings endings[]{{"\r", "\n"}, {"\n", "\r\n"}, {"\r\n", "\r"}};

bool parsed(const Document& actual, Text expected) {
  Document full;
  if (actual.source() != expected || !full.reset(expected) ||
      actual.line_count() != full.line_count() || actual.blocks().size() != full.blocks().size())
    return false;
  for (std::size_t row = 0; row < full.line_count(); ++row)
    if (actual.line_start(row) != full.line_start(row) || actual.line(row) != full.line(row)) return false;
  for (std::size_t i = 0; i < full.blocks().size(); ++i) {
    auto block = full.blocks()[i];
    block.id = actual.blocks()[i].id;
    if (!block.id || block != actual.blocks()[i]) return false;
    for (std::size_t j = 0; j < i; ++j)
      if (actual.blocks()[j].id == block.id) return false;
  }
  return true;
}

bool replay(Row first, Row last, Run a, Run b, Endings br, Text middle, bool reverse, int erase) {
  // Neither parser nor editor supplies the splice boundaries. Keep the
  // first row's structural envelope but the last row's line ending.
  std::string prefix = "# before\r\n";
  prefix.append(first.prefix).append("L ").append(a.open).append(a.unit);
  std::string selected = "x";
  selected.append(a.close).append(" [drop](left)").append(first.suffix).append(br.first);
  selected.append(middle).append(last.prefix).append("**drop** ").append(b.open).append("y");
  std::string right(b.unit);
  right.append(b.close).append(" R");
  std::string tail(br.last);
  tail.append("# after\n# sentinel");
  const auto before = prefix + selected + right + std::string(last.suffix) + tail;
  const bool fold = erase && a.open == b.open && !a.open.contains('[');
  std::string bridge(fold ? Text{} : a.close);
  if (!erase) bridge.append("海");
  const auto caret = prefix.size() + bridge.size();
  if (!fold) bridge.append(b.open);
  const auto after = prefix + bridge + right + std::string(first.suffix) + tail;
  const auto left = prefix.size(), end = left + selected.size();
  const auto anchor = reverse ? end : left, head = reverse ? left : end;

  // x and y cannot match the replacement delimiters. With just one
  // heading, the closing hashes also change, extending the undo splice
  // through the surviving right fragment (ends in R, not a space).
  auto cost = selected.size() + bridge.size();
  if (first.suffix != last.suffix) cost += 2 * right.size() + first.suffix.size() + last.suffix.size();
  Editor e;
  const auto& doc = e.document();
  if (!e.reset(before) || !e.select(anchor, head) || !e.replace("draft") || !e.undo()) return false;
  const auto rev = e.revision(), lead = doc.blocks().front().id, sentinel = doc.blocks().back().id;
  const auto state = [&](bool changed, unsigned edits) {
    return e.revision() == rev + edits && e.can_undo() == changed && e.can_redo() != changed &&
           e.anchor() == (changed ? caret : anchor) && e.head() == (changed ? caret : head) &&
           (!edits || e.history_bytes() == cost) && parsed(doc, changed ? after : before) &&
           doc.blocks().front().id == lead && doc.blocks().back().id == sentinel;
  };
  const auto left_stop = erase ? left - a.unit.size() : left + a.close.size();
  const auto right_stop = caret + (fold ? 0 : b.open.size()) + b.unit.size();
  if (state(false, 0) && (erase ? e.erase_visible(erase) : e.replace_visible("海")) && state(true, 1) &&
      e.move_visible(-1) && e.head() == left_stop && e.select(caret, caret) &&
      e.move_visible(1) && e.head() == right_stop && e.undo() && state(false, 2) &&
      e.redo() && state(true, 3)) return true;
  std::cerr << "erase=" << erase << " selection=" << anchor << ':' << head << " before=[" << before
            << "]\nexpected=[" << after << "] caret=" << caret << " history=" << cost << "\nactual=["
            << doc.source() << "] selection=" << e.anchor() << ':' << e.head()
            << " history=" << e.history_bytes() << '\n';
  return false;
}
} // namespace

int main() {
  std::size_t typed = 0, backspace = 0, deleted = 0;
  for (auto first : rows)
    for (auto last : rows)
      for (auto a : runs)
        for (auto b : runs)
          for (auto br : endings)
            for (Text middle : {"", "mid [港](u)\n \t\r\nmore \u05d0\r"})
              for (bool reverse : {false, true})
                for (int erase : {0, -1, 1}) {
                  // Equal wrappers can fold; don't predict a collision
                  // between different wrappers or across a link edge.
                  if (erase && a.close.back() == b.open.front() &&
                      (a.open != b.open || a.open.contains('['))) continue;
                  if (!replay(first, last, a, b, br, middle, reverse, erase)) return 1;
                  if (!erase) ++typed;
                  else if (erase < 0) ++backspace;
                  else ++deleted;
                }
  std::cout << "visible line edits=" << typed + backspace + deleted << " typed=" << typed
            << " backspace=" << backspace << " delete=" << deleted << '\n';
  return typed == 15552 && backspace == 14256 && deleted == 14256 ? 0 : 2;
}
