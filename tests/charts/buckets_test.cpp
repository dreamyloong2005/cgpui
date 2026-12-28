#include "cgpui/charts/series.hpp"

#include <algorithm>
#include <array>
#include <cmath>
#include <iostream>
#include <limits>

#define CHECK(x) do { if (!(x)) { std::cerr << __LINE__ << ": " #x "\n"; return 1; } } while (false)

namespace {
using namespace cgpui::charts;

// Deliberately scan the full geometry without using the block index. For each
// run and column select the four representatives independently of their order.
bool matches(const SeriesGeometry& reduced, const SeriesGeometry& full,
             double left, double right, std::size_t pixels) {
  if (reduced.visible != full.visible) return false;
  const auto& raw = full.vertices;
  const auto column = [&](std::size_t index) {
    const auto x = raw[index].point.x;
    if (x < left) return std::size_t{0};
    if (x > right) return pixels + 1;
    const auto slot = static_cast<std::size_t>((x - left) / (right - left) * pixels);
    return std::min(slot + 1, pixels);
  };
  std::size_t output = 0;
  for (std::size_t i = 0; i < raw.size();) {
    std::size_t end = i + 1, low = i, high = i;
    while (end < raw.size() && !raw[end].start && column(end) == column(i)) {
      if (raw[end].point.y < raw[low].point.y) low = end;
      if (raw[end].point.y > raw[high].point.y) high = end;
      ++end;
    }
    std::array selected{i, end - 1, low, high};
    std::ranges::sort(selected);
    const auto last = std::unique(selected.begin(), selected.end());
    for (auto it = selected.begin(); it != last; ++it) {
      if (output >= reduced.vertices.size()) return false;
      const auto& v = reduced.vertices[output++];
      const auto& ref = raw[*it];
      if (v.index != ref.index || v.point != ref.point || v.start != ref.start) return false;
    }
    i = end;
  }
  return output == reduced.vertices.size();
}
} // namespace

int main() {
  constexpr std::size_t count = 1'000'000;
  constexpr std::size_t spike = 517'421;
  constexpr std::size_t missing = 657'407;
  constexpr auto gap = std::numeric_limits<double>::quiet_NaN();
  std::vector<Sample> data;
  data.reserve(count);
  for (std::size_t i = 0; i < count; ++i) {
    const double x = static_cast<double>(i) + static_cast<double>(i % 7) / 10;
    const double y = static_cast<double>((i * 17) % 97) - 48;
    data.push_back({x, y});
  }
  data[spike].y = 1e8;
  data[spike + 1].y = -1e8;
  data[missing].y = gap;
  for (auto i = 800'000; i < 800'256; ++i) data[i].y = gap;

  Series stream;
  const std::span<const Sample> samples(data);
  // Misaligned chunks exercise extending previous, partially filled blocks.
  for (std::size_t i = 0; i < count; i += 997)
    CHECK(stream.append(samples.subspan(i, std::min<std::size_t>(997, count - i))));

  constexpr std::size_t pixels = 1024;
  const auto left = data.front().x;
  const auto right = data.back().x;
  const auto reduced = stream.geometry(left, right, pixels);
  CHECK(reduced.visible == count && reduced.inspected < count / 10);
  CHECK(reduced.vertices.size() <= 4 * (pixels + 2));
  {
    const auto full = stream.geometry(left, right, pixels, Sampling::full);
    CHECK(full.visible == count && full.inspected == count && full.vertices.size() == count - 257);
    for (const auto& v : full.vertices) {
      CHECK(v.point == data[v.index]);
      CHECK(v.start == (v.index == 0 || v.index == missing + 1 || v.index == 800'256));
    }
    CHECK(matches(reduced, full, left, right, pixels));
  }
  CHECK(std::ranges::find(reduced.vertices, spike, &Vertex::index) != reduced.vertices.end());
  CHECK(std::ranges::find(reduced.vertices, spike + 1, &Vertex::index) != reduced.vertices.end());
  CHECK(stream.nearest(data[missing].x) == missing);

  for (std::size_t center : {spike, missing, std::size_t{800'000}}) {
    const auto lo = data[center - 5000].x + 0.02;
    const auto hi = data[center + 5000].x - 0.02;
    for (std::size_t width : {1, 17, 512}) {
      const auto zoom = stream.geometry(lo, hi, width);
      CHECK(zoom.visible == 9999 && zoom.inspected <= zoom.visible + 2);
      CHECK(matches(zoom, stream.geometry(lo, hi, width, Sampling::full), lo, hi, width));
    }
  }
  const auto hole = stream.geometry(data[800'000].x, data[800'255].x, 1);
  CHECK(hole.visible == 256 && hole.inspected < 10 && hole.vertices.empty());

  const auto version = stream.version();
  data.clear();
  for (std::size_t i = 0; i < 512; ++i)
    data.push_back({static_cast<double>(count + i), i == 23 ? 1e9 : 1});
  CHECK(stream.append(data) && stream.version() == version + 1);
  const auto hi = data.back().x;
  const auto tail = stream.geometry(right, hi, 1);
  CHECK(tail.inspected < 40 && tail.visible == 513);
  CHECK(matches(tail, stream.geometry(right, hi, 1, Sampling::full), right, hi, 1));
  CHECK(std::ranges::find(tail.vertices, count + 23, &Vertex::index) != tail.vertices.end());
  return 0;
}
