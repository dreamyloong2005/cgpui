#include "cgpui/markdown/editor.hpp"

#include <array>
#include <iostream>
#include <string>
#include <string_view>
#include <vector>

#define CHECK(...) do { if (!(__VA_ARGS__)) { std::cerr << __LINE__ << ": " #__VA_ARGS__ "\n"; return false; } } while (false)

namespace {
using namespace cgpui::markdown;
using Text = std::string_view;
struct Frame { Text prefix, next; };
struct Run { Text open, close; std::array<Text, 4> units; };
struct Stop { std::size_t raw; Text open, close, next; };
struct Page { std::string bytes; std::vector<Stop> stops; };

// Each unit spells one visible grapheme in the source. Cuts are strictly
// inside a wrapper, never between the two halves of an escape or joiner.
constexpr Run runs[]{
    {"~~***", "***~~", {"海", "👩🏽‍💻", "e\u0301", "湾"}},
    {"[**", "**](docs/a(b).md)", {"A", "\\|", "🇨🇳", "B"}},
    {"``", "``", {"*", "[", "_", "~"}},
    {"~~[*", "*](目录/图)~~", {"א", "ב", "\\*", "ג"}},
    {"[`", "`](src/main.cpp)", {"9", "(", "中", ")"}},
    {"**", "**", {"x", "\\_", "\\[", "y"}},
    {"~~__", "__~~", {"港", "🌊", "\\\\", "口"}}};

Page page(Frame frame, Text ending) {
  Page p;
  p.bytes = "# lead\r\n";
  p.bytes.append(frame.prefix).append("L");
  for (const auto& run : runs) {
    p.bytes += run.open;
    for (std::size_t i = 0; i < run.units.size(); ++i) {
      if (i) p.stops.push_back({p.bytes.size(), run.open, run.close, run.units[i]});
      p.bytes += run.units[i];
    }
    p.bytes += run.close;
  }
  p.bytes.append("R").append(ending).append("# tail\r# sentinel");
  return p;
}

bool same(const Document& actual, Text bytes) {
  Document full;
  CHECK(actual.source() == bytes && full.reset(bytes));
  CHECK(actual.line_count() == full.line_count() && actual.blocks().size() == full.blocks().size());
  for (std::size_t row = 0; row < full.line_count(); ++row)
    CHECK(actual.line_start(row) == full.line_start(row) && actual.line(row) == full.line(row));
  for (std::size_t i = 0; i < full.blocks().size(); ++i) {
    auto block = full.blocks()[i];
    block.id = actual.blocks()[i].id;
    CHECK(block.id && block == actual.blocks()[i]);
  }
  return true;
}

bool replay(const Page& p, Stop anchor, Stop head, Frame frame, Text ending) {
  // Construct the exact splice without consulting the inline parser.
  // Within one link each half keeps its URL; across two links the halves
  // keep different destinations and every intervening wrapper vanishes.
  const auto& left = anchor.raw < head.raw ? anchor : head;
  const auto& right = anchor.raw < head.raw ? head : anchor;
  std::string insert(left.close);
  insert.append(ending).append(frame.next).append(right.open);
  const auto caret = left.raw + insert.size();
  auto expected = p.bytes;
  expected.replace(left.raw, right.raw - left.raw, insert);

  Editor e;
  const auto& doc = e.document();
  CHECK(e.reset(p.bytes) && e.select(anchor.raw, head.raw) && e.replace("draft") && e.undo());
  CHECK(e.can_redo() && !e.can_undo() && e.anchor() == anchor.raw && e.head() == head.raw);
  const auto rev = e.revision(), tail = doc.blocks().back().id;
  const auto split = [&] {
    if (doc.source() != expected || e.anchor() != caret || e.head() != caret) {
      std::cerr << "expected=[" << expected << "] at " << caret
                << "\nactual=[" << doc.source() << "] at " << e.anchor() << ':' << e.head() << '\n';
      return false;
    }
    return same(doc, expected) && doc.blocks().back().id == tail && e.can_undo() && !e.can_redo();
  };
  CHECK(e.break_visible() && split() && e.revision() == rev + 1);
  const auto bytes = e.history_bytes();
  CHECK(bytes && bytes <= right.raw - left.raw + insert.size());
  CHECK(e.move_visible(1) && e.head() == caret + right.next.size() && e.move_visible(-1));
  CHECK(e.anchor() == caret && e.head() == caret);
  CHECK(e.undo() && !e.can_undo() && e.can_redo() && e.history_bytes() == bytes);
  CHECK(same(doc, p.bytes) && doc.blocks().back().id == tail && e.anchor() == anchor.raw && e.head() == head.raw);
  CHECK(e.redo() && split() && e.history_bytes() == bytes && e.revision() == rev + 3);
  return true;
}
} // namespace

int main() {
  constexpr Frame frames[]{
      {"", ""}, {"> ", "> "}, {"> > ", "> > "}, {"  - ", "  - "},
      {"- [X] ", "- [ ] "}, {"009. [x] ", "010. [ ] "}, {"> 99) ", "> 100) "},
      {"> > 009) [ ] ", "> > 010) [ ] "}};
  std::size_t collapsed = 0, forward = 0, reverse = 0;
  for (auto frame : frames)
    for (Text ending : {"\r", "\n", "\r\n"}) {
      const auto p = page(frame, ending);
      for (auto a : p.stops)
        for (auto b : p.stops) {
          if (!replay(p, a, b, frame, ending)) {
            std::cerr << "selection=" << a.raw << ':' << b.raw << " source=[" << p.bytes << "]\n";
            return 1;
          }
          if (a.raw == b.raw) ++collapsed;
          else if (a.raw < b.raw) ++forward;
          else ++reverse;
        }
    }
  std::cout << "visible breaks=" << collapsed + forward + reverse << " collapsed=" << collapsed
            << " forward=" << forward << " reverse=" << reverse << '\n';
  return collapsed == 504 && forward == 5040 && reverse == 5040 ? 0 : 2;
}
