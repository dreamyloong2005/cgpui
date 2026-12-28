#include "cgpui/charts/chart.hpp"
#include "cgpui/ui/paint.hpp"

#include <algorithm>
#include <array>
#include <limits>
#include <iostream>

#define CHECK(...) do { if (!(__VA_ARGS__)) { std::cerr << __LINE__ << ": " #__VA_ARGS__ "\n"; return 1; } } while (false)

int main() {
  using namespace cgpui;
  using namespace cgpui::charts;
  Series signal;
  Chart empty({0}), chart({11});
  constexpr Rect bounds{{10, 22}, {1120, 502}};
  CHECK(!empty.layout(bounds));
  CHECK(!chart.layout({}) && !chart.layout(bounds, {0}) && !chart.layout(bounds, {6}));
  CHECK(!chart.layout(bounds, {std::numeric_limits<float>::quiet_NaN()}));
  CHECK(chart.add(signal, "Series", {1, 0, 0}));
  CHECK(!chart.toggle(2) && !chart.set_kind(1, Kind::area));
  CHECK(chart.layout(bounds) && chart.metrics().vertices == 0);
  PaintList list;
  const auto paint = [&] {
    list.clear();
    chart.paint(list, workbench_theme({}));
    return std::ranges::count(list.commands(), PaintCommandKind::image, &PaintCommand::kind);
  };
  CHECK(!paint() && list.image_uploads().empty());
  std::vector<Sample> samples;
  for (int i = 0; i <= 10000; ++i)
    samples.push_back({static_cast<double>(i), 1.0 + i % 3});
  CHECK(signal.append(samples));
  CHECK(chart.layout(bounds) && paint() == 1 && list.commands().size() < 100);
  CHECK(list.image_uploads().size() == 1 && list.image_invalidations().size() == 1);
  const auto stats = chart.metrics();
  CHECK(stats.width == 1024 && stats.height == 422 && stats.vertices <= 4096);
  CHECK(stats.bytes == 1024 * 422 * 4 && stats.uploads == 1 && stats.builds == 1);
  CHECK(chart.layout({{99, 88}, bounds.size}));
  CHECK(paint() == 1 && list.image_uploads().empty() && list.image_invalidations().empty());
  CHECK(chart.metrics().builds == 1 && chart.metrics().queries == stats.queries);
  chart.request_upload();
  CHECK(paint() == 1 && chart.metrics().uploads == 2 && chart.metrics().builds == 1);
  CHECK(chart.layout({{}, {1120, 370}}) && paint() == 1);
  CHECK(chart.metrics().queries == stats.queries && chart.metrics().builds == 2);
  CHECK(chart.layout(bounds, {2}) && paint() == 1);
  CHECK(chart.metrics().width == 2048 && chart.metrics().height == 844);
  CHECK(chart.metrics().queries == stats.queries + 1 && chart.metrics().builds == 3);
  CHECK(chart.viewport().show({1000, 2000}) && chart.layout(bounds));
  CHECK(chart.metrics().visible == 1001);
  const auto before = chart.metrics();
  CHECK(signal.append(std::array{Sample{10001, 35}}));
  CHECK(chart.layout(bounds) && chart.metrics().queries == before.queries);
  CHECK(chart.metrics().builds == before.builds && chart.y_range().high < 4);
  CHECK(chart.viewport().reset() && chart.layout(bounds));
  CHECK(chart.metrics().queries == before.queries + 1 && chart.y_range().high > 35);
  chart.set_sampling(Sampling::full);
  CHECK(chart.layout(bounds) && chart.metrics().vertices == signal.size());
  CHECK(chart.metrics().inspected == signal.size());
  CHECK(chart.toggle(0) && chart.layout(bounds) && !paint());
  CHECK(!chart.enabled(0) && !chart.metrics().visible && list.image_uploads().empty());
  CHECK(chart.toggle(0) && chart.layout(bounds) && paint() == 1 && !list.image_uploads().empty());
  return 0;
}
