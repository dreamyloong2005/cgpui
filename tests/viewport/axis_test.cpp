#include "cgpui/viewport/axis_index.hpp"

#include <algorithm>
#include <iostream>
#include <limits>
#include <random>
#include <vector>

#define CHECK(x) do { if (!(x)) { std::cerr << __LINE__ << ": " #x "\n"; return 1; } } while (false)

int main() {
  using namespace cgpui;
  AxisIndex empty(0, 20);
  CHECK(empty.visible(0, 15).end == 0 && empty.index_at(1) == 0);
  AxisIndex large(1'000'000'000, 30.25);
  CHECK(large.overrides() == 0 && large.total() == 30'250'000'000.0);
  CHECK(large.index_at(large.total() - 0.01) == large.count() - 1);
  const auto last = large.visible(large.total() - 30.25, 30.25);
  CHECK(last.first == 999'999'999 && last.end == large.count());
  CHECK(large.visible(-10, 10, 4).end == 0 && large.visible(0, 30.25).end == 1);
  CHECK(!large.resize(0, 0) && !large.resize(0, std::numeric_limits<double>::infinity()));
  const auto anchor = large.anchor(large.offset(900'000'000) + 12.5);
  CHECK(large.resize(2, 20.25) && large.resize(910'000'000, 18) && large.overrides() == 2);
  CHECK(large.restore(anchor, 800) == large.offset(anchor.index) + 12.5);
  CHECK(large.resize(anchor.index, 5) && large.index_at(large.restore(anchor, 800)) == anchor.index);
  CHECK(large.restore({large.count(), 0}, 800) == large.total() - 800);

  // Compare against a linear scan after arbitrary updates, in both directions.
  AxisIndex axis(301, 20);
  std::vector<double> sizes(axis.count(), 20);
  std::mt19937 rng(526);
  for (int iteration = 0; iteration < 3000; ++iteration) {
    const auto changed = rng() % sizes.size();
    sizes[changed] = iteration % 3 == 0 ? 20 : (1 + rng() % 250) / 4.0;
    CHECK(axis.resize(changed, sizes[changed]));
    const auto start = static_cast<double>(rng() % 9000) - 50;
    const auto length = 1 + rng() % 600;
    const auto range = axis.visible(start, length);
    double y = 0;
    AxisRange expected;
    for (std::size_t i = 0; i < sizes.size(); ++i) {
      if (y < start + length && y + sizes[i] > start) {
        if (!expected.end) expected.first = i;
        expected.end = i + 1;
      }
      y += sizes[i];
    }
    CHECK(axis.total() == y && range.first == expected.first && range.end == expected.end);
    CHECK(axis.index_at(axis.offset(changed)) == changed);
  }
  for (std::size_t i = 0; i < axis.count(); ++i) CHECK(axis.resize(i, 20));
  CHECK(axis.overrides() == 0 && axis.total() == 6020);
  CHECK(axis.visible(60, 20, 2).first == 1 && axis.visible(60, 20, 2).end == 6);
  CHECK(axis.visible(60, 0, 2).end == 0);
}
