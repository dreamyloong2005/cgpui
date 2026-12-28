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
struct Frame { Text prefix, suffix; };
struct Run { Text open, close; std::array<Text, 3> units; };
struct Stop { std::size_t begin, end; };
struct Page { std::string source; std::vector<Stop> stops; };

// Independent oracle: each literal below is the source spelling of ONE
// displayed grapheme. Wrappers survive iff any of their contents survive.
// Neither the parser nor the editor supplies the expected byte positions.
constexpr Run runs[]{
    {"~~***", "***~~", {"海", "👩🏽‍💻", "e\u0301"}},
    {"[**", "**](docs/a(b).md)", {"A", "\\|", "🇨🇳"}},
    {"``", "``", {"*", "x", "~"}},
    {"![*", "*](sun.png)", {"א", "ב", "\\*"}},
    {"**", "**", {"星", "🌊", "9"}},
    {"", "", {"\\_", "\\[", "\\\\"}}};

Page page(Frame frame, std::size_t lo = 0, std::size_t hi = 0) {
  Page result;
  auto& source = result.source;
  const auto put = [&](Text unit) {
    const auto begin = source.size();
    source += unit;
    result.stops.push_back({begin, source.size()});
  };
  source += frame.prefix;
  put("L"); // Leave a neighbour on each side, even after a full deletion.
  std::size_t index = 1;
  for (const auto& run : runs) {
    bool opened = false;
    for (Text unit : run.units) {
      const auto i = index++;
      if (lo <= i && i < hi) continue;
      if (!opened) source += run.open;
      opened = true;
      put(unit);
    }
    if (opened) source += run.close;
  }
  put("R");
  source += frame.suffix;
  return result;
}

bool replay(const Page& before, const Page& after, std::size_t lo, std::size_t hi, int step, int erase) {
  Editor e;
  const auto& doc = e.document();
  const auto& stops = before.stops;
  // Start on the *other* side of the hidden markers from the target.
  const auto anchor = step > 0 ? stops[lo - 1].end : stops[hi].begin;
  CHECK(e.reset(before.source) && e.select(anchor, anchor) && e.replace("draft") && e.undo());
  const auto revision = e.revision(), bytes = e.history_bytes();
  if (erase) {
    for (std::size_t i = 0; i < hi - lo; ++i) {
      const auto want = step > 0 ? stops[lo + i].end : stops[hi - i - 1].begin;
      CHECK(e.move_visible(step, true) && e.anchor() == anchor && e.head() == want);
    }
    const auto end = e.head();
    for (std::size_t i = lo; i < hi; ++i) CHECK(e.move_visible(-step, true) && e.anchor() == anchor);
    CHECK(e.head() == anchor && e.select(anchor, end));
  }
  CHECK(e.revision() == revision && e.history_bytes() == bytes && !e.can_undo() && e.can_redo());
  const auto head = e.head();
  CHECK(e.erase_visible(erase ? erase : step) && doc.source() == after.source);
  CHECK(e.revision() == revision + 1 && e.can_undo() && !e.can_redo());
  const auto caret = e.head(), cost = e.history_bytes();
  // Either affinity at the seam is valid. In both cases the next arrow
  // must traverse the surviving neighbour, not a delimiter or address.
  const auto left = after.stops[lo - 1], right = after.stops[lo];
  CHECK(cost && e.anchor() == caret && left.end <= caret && caret <= right.begin);
  CHECK(e.move_visible(-1) && e.anchor() == left.begin && e.head() == left.begin);
  CHECK(e.select(caret, caret) && e.move_visible(1) && e.anchor() == right.end && e.head() == right.end);
  CHECK(e.undo() && doc.source() == before.source && e.anchor() == anchor && e.head() == head);
  CHECK(!e.can_undo() && e.can_redo() && e.history_bytes() == cost);
  CHECK(e.redo() && doc.source() == after.source && e.anchor() == caret && e.head() == caret);
  CHECK(!e.can_redo() && e.history_bytes() == cost && e.revision() == revision + 3);
  return true;
}
} // namespace

int main() {
  constexpr Frame frames[]{
      {"", ""}, {"# lead\r\n  ### ", " ###  \r# tail"}, {"- [X] ", "\r\n- next"},
      {"> > ", "\n# end"}, {"> 009) [ ] ", "\r> next"},
      {"a|b|c\r\n---|---:|:---\nkeep|  ", "  |last\r# end"}};
  std::size_t selected = 0, collapsed = 0;
  for (const auto frame : frames) {
    const auto before = page(frame);
    for (std::size_t lo = 1; lo + 1 < before.stops.size(); ++lo)
      for (auto hi = lo + 1; hi < before.stops.size(); ++hi) {
        const auto after = page(frame, lo, hi);
        for (int step : {-1, 1})
          for (int erase : {-1, 0, 1}) {
            if (!erase && hi != lo + 1) continue; // No selection: erase just one unit.
            if (!replay(before, after, lo, hi, step, erase)) {
              std::cerr << "range=" << lo << ':' << hi << " step=" << step << " erase=" << erase
                        << "\nsource=[" << before.source << "]\nexpected=[" << after.source << "]\n";
              return 1;
            }
            ++(erase ? selected : collapsed);
          }
      }
  }
  std::cout << "visible edits=" << selected + collapsed << " selected=" << selected << " collapsed=" << collapsed << '\n';
  return selected == 4104 && collapsed == 216 ? 0 : 2;
}
