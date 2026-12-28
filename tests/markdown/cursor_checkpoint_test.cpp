#include "../../src/markdown/line_window_internal.hpp"

#include <algorithm>
#include <iostream>
#include <string>

#define CHECK(x) do { if (!(x)) { std::cerr << __LINE__ << ": " #x "\n"; return 1; } } while (false)

int main() {
  using namespace cgpui::markdown::detail;
  const std::string prefix = "# a\r\n";
  const auto base = prefix.size();
  const auto flags = [](std::size_t count) {
    std::string line;
    while (count--) line += "🇦";
    return line;
  };
  const auto row = flags(line_budget);
  LineCheckpoints cache;
  auto& spans = cache.for_line(7, base);
  std::vector<std::size_t> offsets;
  CHECK(!cache.can_rebase(7, prefix + row, base, base));
  index_near(row, base, row.size(), offsets, &spans);
  CHECK(spans.size() == 4 && spans.back().end == row.size());
  CHECK(!cache.can_rebase(8, prefix + row, base, base));
  CHECK(!cache.can_rebase(7, prefix + row, base - 1, base));
  CHECK(!cache.can_rebase(7, prefix + row, base + 1, base));
  CHECK(!cache.can_rebase(7, prefix, base, base + 1));
  CHECK(!cache.can_rebase(7, prefix + row, base, base + 72));
  CHECK(!cache.can_rebase(7, prefix + row, base, base + 4));
  CHECK(cache.can_rebase(7, prefix + row, base, base + 64));
  for (const std::string before : {"a", "👋", "👍🏾", "🇨🇩", "e\u0301"}) {
    const auto end = base + before.size();
    CHECK(cache.can_rebase(7, prefix + before + row, base, end));
    for (const auto* rest : {"\u0301", "🏻", "\u200d💻", "\ufe0f"})
      CHECK(!cache.can_rebase(7, prefix + before + rest + row, base, end));
  }
  CHECK(!cache.can_rebase(7, prefix + "x\n" + row, base, base + 2));
  CHECK(!cache.can_rebase(7, prefix + "x\u200d" + row, base, base + 4));

  // These four pairs still cross the same grid points after adding a
  // byte at the start. They no longer cross them after adding seven more.
  cache.rebase(0, 1);
  CHECK(cache.for_line(8, base).size() == 4);
  CHECK(spans.front().begin == line_budget - 7 && spans.back().end == row.size() + 1);
  cache.rebase(0, 7);
  CHECK(cache.for_line(9, base).empty());
  index_near("12345678" + row, base, row.size(), offsets, &spans);
  CHECK(spans.size() == 4 && spans.front().end == line_budget);
  cache.rebase(8, 0);
  CHECK(cache.for_line(10, base).empty());

  // The crossing ending exactly at the splice can absorb a new mark.
  // Older crossings survive, including their original line-relative offsets.
  const auto seam = 3 * line_budget;
  index_near(row, base, row.size(), offsets, &spans);
  cache.keep_prefix(10, base + seam);
  CHECK(cache.for_line(11, base).size() == 2);
  CHECK(spans.front().begin == line_budget - 8 && spans.back().end == 2 * line_budget);
  const auto marked = std::string(row).insert(seam, "\u0301");
  index_near(marked, base, seam, offsets, &spans);
  CHECK(spans.size() >= 3 && spans[2].begin == seam - 8 && spans[2].end == seam + 2);
  CHECK(!std::ranges::binary_search(offsets, base + seam));
  CHECK(std::ranges::binary_search(offsets, base + seam + 2));
  cache.keep_prefix(12, base + marked.size());
  CHECK(cache.for_line(13, base).empty());
  auto revision = 13u;
  for (auto begin : {base, base - 1}) {
    index_near(row, base, row.size(), offsets, &spans);
    cache.keep_prefix(revision, begin);
    ++revision;
    CHECK(cache.for_line(revision, base).empty());
  }

  // A cold lookup inside the second cluster can restart in the gap.
  // Visit the missing prefix and the gap in either order, without
  // duplicating a crossing when the two cached regions meet.
  for (auto tail : {"\u0301", "\u200d💻"}) {
    std::string cluster = "e";
    while (cluster.size() < 4 * line_budget) cluster += tail;
    const auto gap = std::string(2 * line_budget, 'x');
    const auto start = cluster.size() + gap.size(), end = start + cluster.size();
    const auto line = cluster + gap + cluster + "z";
    for (bool right_first : {true, false}) {
      Crossings seen;
      if (!right_first) index_near(line, base, 0, offsets, &seen);
      index_near(line, base, end, offsets, &seen);
      CHECK(!seen.empty());
      if (right_first) CHECK(seen.front().begin >= cluster.size());
      CHECK(offsets.size() == 3 && offsets[0] == base + start && offsets[1] == base + end);
      index_near(line, base, start, offsets, &seen);
      index_near(line, base, 0, offsets, &seen);
      CHECK(seen.front().begin == 0 && seen.front().end == cluster.size());
      CHECK(seen.back().begin == start && seen.back().end == end);
      for (std::size_t i = 1; i < seen.size(); ++i) CHECK(seen[i - 1].end <= seen[i].begin);
    }
  }
  return 0;
}
