#include "cgpui/charts/series.hpp"

#include <array>
#include <cmath>
#include <initializer_list>
#include <iostream>
#include <limits>
#include <stdexcept>
#include <utility>

#define CHECK(x) do { if (!(x)) { std::cerr << __LINE__ << ": " #x "\n"; return 1; } } while (false)

namespace {
using namespace cgpui::charts;
constexpr auto nan_y = std::numeric_limits<double>::quiet_NaN();
constexpr auto inf = std::numeric_limits<double>::infinity();

bool indices(const SeriesGeometry& g, std::initializer_list<std::size_t> expected) {
  if (g.vertices.size() != expected.size()) return false;
  std::size_t i = 0;
  for (auto index : expected) {
    if (g.vertices[i++].index != index) return false;
  }
  return true;
}
} // namespace

int main() {
  Series series;
  const SeriesSource& source = series;
  CHECK(!source.size() && !source.version() && !source.nearest(0));
  CHECK(series.append({}) && !source.version());
  CHECK(!source.geometry(0, 1, 100).inspected);
  try {
    (void)source.at(0);
    return 1;
  } catch (const std::out_of_range&) {}

  const Sample data[]{{-2, 2}, {0, 7}, {1, -1}, {2, 4}, {3, nan_y},
                      {5, 1}, {7, inf}, {9, -inf}, {11, 2}, {12, 3}};
  CHECK(series.append(data) && source.version() == 1 && source.size() == 10);
  CHECK(source.at(3) == data[3] && std::isnan(source.at(4).y));
  CHECK(source.nearest(-100) == 0 && source.nearest(100) == 9);
  CHECK(source.nearest(3) == 4 && source.nearest(4) == 4 && source.nearest(4.01) == 5);
  CHECK(source.nearest(0.5) == 1 && !source.nearest(nan_y) && !source.nearest(inf));
  for (double bad : {12.0, 10.0, nan_y, inf, -inf}) {
    CHECK(!series.append(std::array{Sample{bad, 1}}));
    CHECK(!series.append(std::array{Sample{13, 0}, Sample{bad, 0}}));
    CHECK(source.version() == 1 && source.size() == 10 && source.at(9) == data[9]);
  }
  CHECK(!series.append(std::array{Sample{13, 1}, Sample{13, 2}}));
  CHECK(series.append({}) && source.version() == 1);

  for (auto mode : {Sampling::extrema, Sampling::full}) {
    const auto view = source.geometry(0, 11, 30, mode);
    CHECK(view.visible == 8 && view.inspected == 10);
    CHECK(indices(view, {0, 1, 2, 3, 5, 8, 9}));
    for (const auto& v : view.vertices) {
      CHECK(v.start == (v.index == 0 || v.index == 5 || v.index == 8));
      CHECK(v.point == data[v.index] && std::isfinite(v.point.y));
    }
    const auto gap = source.geometry(7, 9, 1, mode);
    CHECK(gap.visible == 2 && gap.vertices.empty());
    const auto bridge = source.geometry(0.1, 0.9, 1, mode);
    CHECK(!bridge.visible && bridge.inspected == 2 && indices(bridge, {1, 2}));
    CHECK(bridge.vertices.front().start && !bridge.vertices.back().start);
    CHECK(source.geometry(3.1, 4.9, 1, mode).vertices.empty());
    CHECK(source.geometry(-100, -3, 2, mode).vertices.empty());
    CHECK(source.geometry(13, 20, 2, mode).vertices.empty());
    CHECK(indices(source.geometry(0, 0, 1, mode), {0, 1, 2}));
    CHECK(indices(source.geometry(5, 5, 1, mode), {5}));
    CHECK(source.geometry(0, 1, 0, mode).vertices.empty());
    CHECK(source.geometry(1, 0, 1, mode).vertices.empty());
    CHECK(source.geometry(nan_y, 2, 1, mode).vertices.empty());
    CHECK(source.geometry(0, inf, 1, mode).vertices.empty());
  }

  // The maximum can precede the minimum. Equal extrema retain their first hit.
  Series peaks;
  const Sample values[]{{0, 0}, {1, 10}, {2, 10}, {3, -10}, {4, 0}, {5, 1}};
  CHECK(peaks.append(values));
  CHECK(indices(peaks.geometry(0, 5, 1), {0, 1, 3, 5}));
  CHECK(indices(peaks.geometry(0, 5, 1, Sampling::full), {0, 1, 2, 3, 4, 5}));
  CHECK(peaks.nearest(2) == 2);

  constexpr auto huge = std::numeric_limits<double>::max();
  Series extremes;
  const Sample wide[]{{-huge, 1}, {-huge / 2, 1}, {0, 1}, {huge / 2, 1}, {huge, 1}};
  CHECK(extremes.append(wide));
  CHECK(indices(extremes.geometry(-huge, huge, 2), {0, 1, 2, 4}));
  CHECK(indices(extremes.geometry(-huge, huge, std::numeric_limits<std::size_t>::max()),
                {0, 1, 2, 3, 4}));

  Series moved(std::move(series));
  CHECK(!series.size() && moved.size() == 10);
  CHECK(moved.append(std::array{Sample{13, 6}}) && moved.version() == 2);
  CHECK(moved.nearest(13) == 10 && series.append(values));
  return 0;
}
