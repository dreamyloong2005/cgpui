#include "element_flex_css_internal.hpp"

#include <algorithm>
#include <iostream>
#include <limits>
#include <stdexcept>

namespace {
using namespace cgpui;
using namespace cgpui::flex_detail;
using Counts = std::vector<std::size_t>;

Counts collect(const FlexStyle& style, float available, float gap, const std::vector<float>& sizes) {
  Context ctx{{}, style, axes(style), {}, {}, {}, gap};
  (ctx.axes.main.horizontal ? ctx.content.width : ctx.content.height) = available;
  std::vector<Item> items(sizes.size());
  for (std::size_t i = 0; i < items.size(); ++i) {
    items[i].lengths.hypothetical = std::max(0.F, sizes[i]);
    items[i].lengths.outer_extra = std::min(0.F, sizes[i]);
  }
  Counts counts;
  std::size_t first = 0;
  for (auto line : break_lines(items, ctx)) {
    if (line.begin != first || line.end <= first) throw std::runtime_error("invalid line boundary");
    counts.push_back(line.end - first);
    first = line.end;
  }
  if (first != items.size()) throw std::runtime_error("missing flex items");
  return counts;
}

void check(const char* name, const Counts& got, const Counts& expected) {
  if (got != expected) {
    for (auto count : got) std::cerr << count << ' ';
    throw std::runtime_error(name);
  }
}

void wrapping() {
  FlexStyle style;
  style.line_count = 10000;
  check("empty", collect(style, 100, 10, {}), {});
  check("nowrap", collect(style, 20, 20, {20, 20, 20}), {3});
  style.wrap = FlexWrap::wrap;
  check("non-balanced count", collect(style, 100, 20, {20, 20, 20}), {3});
  check("exact fit", collect(style, 100, 0, {100, 0, 0, 1}), {3, 1});
  check("gap", collect(style, 100, 1, {100, 0, 0, 1}), {1, 3});
  check("oversize", collect(style, 100, 0, {150, 0, 0, 1}), {1, 3});
  check("negative margins", collect(style, 100, 0, {90, -20, 30, 20}), {3, 1});
  check("fractional gap", collect(style, 1, .25F, {.25F, .5F, 0}), {2, 1});
}

// Geometries from css/css-flexbox/balance: assert every sequence, not
// just the line count (also produced by an ordinary greedy partition).
void balancing() {
  FlexStyle style{.wrap = FlexWrap::wrap, .balance = true};
  check("balance-001", collect(style, 100, 10, {25, 25, 25, 25}), {2, 2});
  style.direction = FlexFlow::column;
  check("balance-002", collect(style, 100, 10, {25, 25, 25, 25}), {2, 2});
  style.direction = FlexFlow::row;
  style.wrap = FlexWrap::wrap_reverse;
  check("balance-003", collect(style, 100, 10, {25, 25, 25, 25}), {2, 2});
  check("balance-004", collect(style, 100, 0, {100, 0}), {2});
  check("balance-005", collect(style, 100, 10, {20, 20, 20, 20, 100, 20, 20, 20, 10, 70}),
        {2, 2, 1, 3, 2});
  check("balance-complex", collect(style, 250, 10, {100, 20, 40, 70, 20, 10, 250, 20, 50,
        65, 50, 55, 50, 50, 90, 50, 20, 20, 50, 50, 65, 65, 50, 150, 50, 50}),
        {2, 4, 1, 3, 3, 3, 4, 3, 1, 2});
  check("balance-start-bias-002", collect(style, 100, 10, {25, 25, 25, 25, 25, 25, 25,
        100, 25, 25, 25, 25, 25, 25, 25, 25}), {3, 2, 2, 1, 3, 3, 2});
  check("overflowing item", collect(style, 100, 10, {50, 300, 20, 20}), {1, 1, 2});
  check("negative margins", collect(style, 100, 0, {90, -20, 30, 20}), {2, 2});
  check("zero-size", collect(style, 100, 0, {150, 0}), {1, 1});
  check("zero after exact fit", collect(style, 100, 0, {100, 0, 50}), {2, 1});
  style.line_count = 5;
  check("balance-start-bias-003", collect(style, 100, 10, std::vector<float>(7, 25)), {2, 2, 1, 1, 1});
  style.line_count = 3;
  check("zero size tie", collect(style, 100, 0, {0, 0, 0, 0, 0}), {3, 1, 1});
  style.line_count = 2;
  check("indefinite", collect(style, indefinite, 20, {100, 30, 30}), {1, 2});
  style.line_count = std::numeric_limits<int>::max();
  check("clamped count", collect(style, 100, 10, {20, 20, 20}), {1, 1, 1});
}

// Independent oracle: enumerate all 32 ways to cut six items, first
// minimizing admissible line count, then squared error, then start bias.
void exhaustive() {
  constexpr float choices[] = {0, 1, 3, 6};
  FlexStyle style{.wrap = FlexWrap::wrap, .balance = true};
  std::vector<float> sizes(6);
  for (unsigned code = 0; code < 4096; ++code) {
    for (unsigned i = 0; i < 6; ++i) sizes[i] = choices[(code >> (2 * i)) & 3];
    style.line_count = static_cast<int>(code % 4 + 1);
    const float gap = (code % 3 == 1) ? 1.F : 0.F;
    Counts best;
    float minimum = indefinite;
    for (unsigned cuts = 0; cuts < 32; ++cuts) {
      Counts partition;
      float cost = 0;
      float used = 0;
      std::size_t begin = 0;
      for (unsigned i = 0; i < 6; ++i) {
        used += sizes[i] + (i == begin ? 0 : gap);
        if (used > 5 && i != begin) break;
        if (i == 5 || (cuts & (1U << i))) {
          partition.push_back(i - begin + 1);
          begin = i + 1;
          cost += (used - 5) * (used - 5);
          used = 0;
        }
      }
      if (begin != 6 || partition.size() < static_cast<std::size_t>(style.line_count)) continue;
      if (best.empty() || partition.size() < best.size() ||
          (partition.size() == best.size() && (cost < minimum || (cost == minimum && partition > best)))) {
        best = partition;
        minimum = cost;
      }
    }
    check("exhaustive balance", collect(style, 5, gap, sizes), best);
  }
}

} // namespace

int main() {
  try {
    wrapping();
    balancing();
    exhaustive();
  } catch (const std::exception& e) {
    std::cerr << e.what() << '\n';
    return 1;
  }
}
