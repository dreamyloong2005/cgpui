#include "cgpui/markdown/editor.hpp"

#include <iostream>
#include <string>
#include <string_view>

#define CHECK(x) do { if (!(x)) { std::cerr << __LINE__ << ": " #x "\n"; return false; } } while (false)

namespace {
using cgpui::markdown::Editor;
using Text = std::string_view;

std::string repeat(Text text, std::size_t count) {
  std::string out;
  out.reserve(text.size() * count);
  while (count--) out += text;
  return out;
}

// Absolute byte stops, including an independently known predecessor.
// Probe the distant window before any other selection can refresh it.
struct Stop {
  std::size_t at, previous;
};

bool probe(Editor& editor, Text source, Stop stop) {
  Editor fresh;
  CHECK(fresh.reset(source) && editor.document().source() == source);
  CHECK(editor.document().line_count() == fresh.document().line_count());
  const auto same = [&] {
    return editor.anchor() == fresh.anchor() && editor.head() == fresh.head();
  };
  CHECK(fresh.select(stop.at, stop.at) && editor.select(stop.at, stop.at) && same());
  CHECK(fresh.move(-1, true) && fresh.head() == stop.previous);
  CHECK(editor.move(-1, true) && same());
  for (const auto invalid : {stop.at - 1, stop.previous + (stop.at - stop.previous) / 2}) {
    CHECK(!fresh.select(stop.at, invalid) && !editor.select(stop.at, invalid) && same());
    CHECK(!fresh.select(invalid, stop.at) && !editor.select(invalid, stop.at) && same());
  }
  CHECK(fresh.move(1, true) && editor.move(1, true) && same() && editor.head() == stop.at);
  CHECK(fresh.move(1) && editor.move(1) && same());
  CHECK(fresh.move(-1) && editor.move(-1) && same() && editor.head() == stop.at);
  return true;
}

bool splice(Editor& editor, const std::string& source, std::size_t begin, std::size_t end,
            Text insert, Stop before, Stop after) {
  const auto changed = std::string(source).replace(begin, end - begin, insert);
  CHECK(editor.reset(source) && !editor.can_undo() && !editor.can_redo());
  CHECK(probe(editor, source, before));
  CHECK(editor.select(end, begin) && editor.replace(insert));
  const auto caret = editor.head();
  CHECK(editor.anchor() == caret && probe(editor, changed, after));
  CHECK(editor.undo() && editor.anchor() == end && editor.head() == begin);
  CHECK(probe(editor, source, before) && !editor.can_undo() && editor.can_redo());
  CHECK(editor.redo() && editor.anchor() == caret && editor.head() == caret);
  CHECK(probe(editor, changed, after) && !editor.can_redo());
  return true;
}

bool indicators(Editor& editor) {
  const auto run = repeat("🇦🇧", 8192) + "z\r\nend";
  constexpr std::size_t far = 8 * 7000;
  const auto pair = [](std::size_t n) { return Stop{n, n - 8}; };
  CHECK(splice(editor, run, 0, 0, "x", pair(far), pair(far + 1)));
  const std::string prefix = "p\r\n" + std::string(64, 'x');
  const auto at = prefix.size() + far;
  CHECK(splice(editor, prefix + run, 5, 8, "海", pair(at), pair(at)));
  CHECK(splice(editor, prefix + run, 66, 66, "!", pair(at), pair(at + 1)));
  CHECK(splice(editor, prefix + run, 67, 67, "海", pair(at), pair(at + 3)));
  CHECK(splice(editor, prefix + run, 4, 67, "", pair(at), pair(at - 63)));

  // Inserting one indicator, or joining one from the left, changes
  // every pairing. A ZWJ can also consume the first indicator.
  CHECK(splice(editor, run, 0, 0, "🇦", pair(far), pair(far)));
  CHECK(splice(editor, "🇦x" + run, 4, 5, "", pair(far + 5), pair(far)));
  CHECK(splice(editor, "x" + run, 1, 1, "\u200d", pair(far + 1), pair(far + 8)));
  CHECK(splice(editor, "x\u200d\r\n" + run, 4, 6, "", pair(far + 6), pair(far + 8)));
  CHECK(splice(editor, "x" + run, 1, 1, "\r\n", pair(far + 1), pair(far + 3)));

  // The old line ends on a grid crossing. Joining a leading mark must
  // invalidate exactly that stop even though earlier crossings survive.
  const auto flags = repeat("🇦🇧", 960);
  const auto seam = flags.size();
  const auto split = flags + "\r\n\u0301z";
  CHECK(editor.reset(split) && editor.select(seam, seam) && editor.move(-1) && editor.move(1));
  CHECK(editor.erase_forward() && editor.head() == seam + 2 && !editor.select(seam, seam));
  CHECK(editor.move(-1) && editor.head() == seam - 8 && editor.select(seam / 2, seam / 2));
  CHECK(editor.undo() && editor.head() == seam && editor.document().source() == split);
  CHECK(editor.redo() && !editor.select(seam, seam) && editor.select(seam / 2, seam / 2));

  // Reset at the same absolute line origin and byte length, with no
  // intervening edit to clear a stale pairing by accident.
  CHECK(editor.reset("👋" + run) && probe(editor, editor.document().source(), pair(far + 4)));
  CHECK(editor.reset("🇦" + run) && !editor.select(far + 4, far + 4));
  CHECK(probe(editor, editor.document().source(), pair(far)));
  return true;
}

bool oversized(Editor& editor) {
  // A newly joined right-to-left base must invalidate distant stops in
  // a marked run, including supplementary-plane Adlam on a UTF-16 host.
  struct Pair { Text base, mark; };
  constexpr Pair pairs[]{{"\u0712", "\u0730"}, {"\u07d3", "\u07fd"}, {"\u0841", "\u0859"},
                         {"\U0001e92a", "\U0001e944"}};
  for (const auto [letter, mark] : pairs) {
    const auto tail = repeat(mark, 12'000);
    const auto split = letter.size() + 2;
    CHECK(splice(editor, std::string(letter) + "\r\n" + tail + "z", letter.size(), split, "",
                 {split + tail.size(), split}, {letter.size() + tail.size(), 0}));
  }
  const auto marks = repeat("\u0301", 24000);
  const auto n = marks.size();
  CHECK(splice(editor, "e" + marks + "z", 0, 0, "前", {1 + n, 0}, {4 + n, 3}));
  // Removing a line break merges the entire second line's first
  // cluster with the preceding base instead of just shifting it.
  CHECK(splice(editor, "e\r\n" + marks + "z", 1, 3, "", {3 + n, 3}, {1 + n, 0}));
  const auto chain = repeat("\u200d💻", 6000);
  CHECK(splice(editor, "x👩" + chain + "z", 1, 1, "\u200d",
               {5 + chain.size(), 1}, {8 + chain.size(), 0}));
  // A cold distant lookup can have a sparse set of crossings: there
  // is no requirement to have visited the entire safe CJK prefix.
  const auto prefix = repeat("海", 8192);
  const auto start = prefix.size();
  CHECK(splice(editor, prefix + "e" + marks + "z", 3, 6, "x",
               {start, start - 3}, {start - 2, start - 5}));
  return true;
}
} // namespace

int main() {
  Editor editor;
  return indicators(editor) && oversized(editor) ? 0 : 1;
}
