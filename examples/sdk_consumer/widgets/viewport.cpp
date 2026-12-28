#include "cgpui/viewport/axis_index.hpp"

#include <iostream>

int main() {
  using namespace cgpui;
  AxisIndex rows(1'000'000'000, 24);
  constexpr std::size_t row = 900'000'000;
  const double start = rows.offset(row) + 5;
  const auto anchor = rows.anchor(start);
  if (anchor.index != row || anchor.inset != 5 || rows.overrides() != 0) return 1;
  if (!rows.resize(10, 40) || rows.resize(rows.count(), 36) ||
      rows.resize(10, 0) || rows.overrides() != 1) return 2;
  const double restored = rows.restore(anchor, 48);
  if (restored != start + 16 || rows.index_at(restored) != row) return 3;
  // Two rows plus the partially visible third, with one extra on each side.
  const auto slice = rows.visible(restored, 48, 1);
  if (slice.first != row - 1 || slice.end != row + 4) return 4;
  if (!rows.resize(10, 24) || rows.overrides() != 0 || rows.restore(anchor, 48) != start)
    return 5;
  std::cout << "sdk_viewport_consumer: sparse resize, anchor and overscan verified\n";
  return 0;
}
