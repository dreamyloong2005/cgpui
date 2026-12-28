#include "cgpui/markdown/editor.hpp"
#include "cgpui/markdown/inline.hpp"

#include <algorithm>
#include <array>
#include <iostream>
#include <string>
#include <string_view>

#define CHECK(...) do { if (!(__VA_ARGS__)) { std::cerr << __LINE__ << ": " #__VA_ARGS__ "\n"; return false; } } while (false)

namespace {
using namespace cgpui::markdown;
using Text = std::string_view;
using Grid = std::array<std::string, 9>;
struct Word { Text raw, visible, destination{}; };
constexpr Word words[]{
    {"港", "港"}, {"A\\|B", "A|B"}, {"👩🏽‍💻", "👩🏽‍💻"},
    {"[潮](a(b))", "潮", "a(b)"}, {"", ""}, {"אבג", "אבג"},
    {"e\u0301", "e\u0301"}, {"![雨](x.png)", "雨", "x.png"}, {"North pier", "North pier"}};

struct Sample {
  std::string source = "# Before\r\n";
  std::array<TableCell, 9> cells{};
};

// Reconstruct every byte outside the content slots, including mixed line
// endings, padding and the alignment rule. The blank center has a caret
// exactly halfway through its four padding bytes.
Sample sample(const Grid& grid, bool border) {
  Sample out;
  auto& s = out.source;
  for (std::size_t i = 0; i < grid.size(); ++i) {
    if (i % 3 || border) s += '|';
    s += "  ";
    out.cells[i] = {i / 3, i % 3, s.size(), s.size() + grid[i].size()};
    s.append(grid[i]).append(" \t");
    if (i % 3 != 2) continue;
    if (border) s += '|';
    if (i == 2) s += "\r  | :--- | ---: | :---: |\r\n";
    else s += i == 5 ? "\n" : "\r\n";
  }
  s += "# After\n# Tail";
  return out;
}

unsigned bit(Text marker) { return marker == "**" ? 1 : marker == "*" ? 2 : marker == "~~" ? 4 : 0; }

// Check individual attributes, not a particular nesting order for the
// new markers. The expected visible text and destination are fixture data.
bool projects(Text raw, const Word& word, unsigned expected) {
  std::string text;
  for (const auto& span : parse_inline(raw)) {
    if (span.bold + 2U * span.italic + 4U * span.strike != expected || span.code ||
        span.link != word.raw.starts_with('[') || span.image != word.raw.starts_with('!') ||
        raw.substr(span.url_begin, span.url_end - span.url_begin) != word.destination) return false;
    text += raw.substr(span.begin, span.end - span.begin);
  }
  return text == word.visible;
}

bool replay(Text marker, unsigned mask, bool border, std::size_t a, std::size_t b, bool& remove) {
  const TableRange range{1, a / 3, a % 3, b / 3, b % 3};
  const auto [top, bottom] = std::minmax(range.anchor_row, range.head_row);
  const auto [left, right] = std::minmax(range.anchor_column, range.head_column);
  const Text alternate = marker == "*" ? "_" : marker == "**" ? "__" : "~~";
  Grid grid;
  std::array<unsigned, 9> extra{};
  remove = true;
  for (std::size_t i = 0; i < grid.size(); ++i) {
    if (words[i].raw.empty()) continue;
    const Text other = i % 3 == 0 ? "" : i % 3 == 1 ? (marker == "**" ? "*" : "**")
                                                     : (marker == "~~" ? "*" : "~~");
    extra[i] = bit(other);
    const Text old = (mask & (1U << i)) ? (i % 2 ? alternate : marker) : Text{};
    grid[i].append(old).append(other).append(words[i].raw).append(other).append(old);
    CHECK(projects(grid[i], words[i], extra[i] | (old.empty() ? 0U : bit(marker))));
    if (top <= i / 3 && i / 3 <= bottom && left <= i % 3 && i % 3 <= right && old.empty()) remove = false;
  }

  const auto before = sample(grid, border);
  Editor e;
  const auto& doc = e.document();
  CHECK(e.reset(before.source) && e.select(before.cells[a].begin, before.cells[a].begin) &&
        e.select_table_range(before.cells[b].begin));
  const auto revision = e.revision(), tail = doc.blocks().back().id;
  const auto matches = [&](const Sample& want) {
    const auto& head = want.cells[b];
    return doc.source() == want.source && doc.blocks().size() == 4 && doc.blocks()[1].kind == BlockKind::table &&
           doc.blocks().back().id == tail && e.table_range() == range && e.table_cell() == head &&
           e.anchor() == head.begin && e.head() == head.end;
  };
  CHECK(matches(before));
  CHECK(e.toggle_marker(marker) && e.revision() == revision + 1);
  const auto copied = e.copy_table_range();
  CHECK(copied);
  Text rest = *copied;
  for (auto row = top; row <= bottom; ++row) {
    for (auto col = left; col <= right; ++col) {
      const auto i = row * 3 + col;
      const auto raw = rest.substr(0, rest.find_first_of("\t\n"));
      if (words[i].raw.empty() || (!remove && (mask & (1U << i)))) CHECK(raw == grid[i]);
      else CHECK(projects(raw, words[i], extra[i] | (remove ? 0U : bit(marker))));
      grid[i] = raw;
      rest.remove_prefix(raw.size());
      if (col != right || row != bottom) {
        CHECK(rest.starts_with(col != right ? '\t' : '\n'));
        rest.remove_prefix(1);
      }
    }
  }
  // A one-column TSV with a trailing empty field has an extra terminator.
  CHECK(rest == (left == right && grid[bottom * 3 + right].empty() ? "\n" : ""));
  const auto after = sample(grid, border);
  const auto bytes = e.history_bytes();
  CHECK(bytes && matches(after) && e.can_undo() && !e.can_redo());
  CHECK(e.undo() && matches(before) && !e.can_undo() && e.can_redo() && e.history_bytes() == bytes);
  CHECK(e.redo() && matches(after) && !e.can_redo() && e.history_bytes() == bytes && e.revision() == revision + 3);
  return true;
}
} // namespace

int main() {
  std::size_t enabled = 0, removed = 0;
  for (Text marker : {"**", "*", "~~"})
    for (bool border : {false, true})
      for (unsigned mask : {0U, 0x1ffU, 0x155U, 0xaaU, 0x124U, 0x49U})
        for (std::size_t a = 0; a < 9; ++a)
          for (std::size_t b = 0; b < 9; ++b) {
            if (a == 4 && b == 4) continue; // No nonblank target.
            bool remove = false;
            if (!replay(marker, mask, border, a, b, remove)) {
              std::cerr << "marker=" << marker << " border=" << border << " mask=" << mask
                        << " anchor=" << a << " head=" << b << '\n';
              return 1;
            }
            ++(remove ? removed : enabled);
          }
  std::cout << "table format cases=" << enabled + removed << " enabled=" << enabled << " removed=" << removed << '\n';
  return enabled == 2148 && removed == 732 ? 0 : 2;
}
