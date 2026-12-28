#include "cgpui/charts/chart.hpp"
#include "cgpui/ui/paint.hpp"

#include <array>
#include <cmath>
#include <limits>
#include <iostream>

#define CHECK(...) do { if (!(__VA_ARGS__)) { std::cerr << __LINE__ << ": " #__VA_ARGS__ "\n"; return 1; } } while (false)

int main() {
  using namespace cgpui;
  using namespace cgpui::charts;
  constexpr auto gap = std::numeric_limits<double>::quiet_NaN();
  const auto theme = workbench_theme({});
  constexpr Rect bounds{{}, {496, 280}};
  Series data;
  CHECK(data.append(std::array{Sample{0, -900}, Sample{10, 100}, Sample{11, gap},
                               Sample{12, 3}, Sample{13, 3}, Sample{14, gap}, Sample{15, -2}}));
  Chart chart({21});
  CHECK(chart.add(data, "A", {1, 0, 0}) && chart.layout(bounds));
  CHECK(chart.viewport().show({9, 9.5}) && chart.layout(bounds));
  CHECK(chart.metrics().visible == 0 && chart.metrics().vertices == 2);
  CHECK(std::abs(chart.y_range().low + 3) < 1e-8 && std::abs(chart.y_range().high - 53) < 1e-8);
  CHECK(chart.set_kind(0, Kind::scatter) && chart.layout(bounds));
  CHECK(chart.metrics().vertices == 0);
  CHECK(chart.viewport().show({10.1, 11.9}) && chart.set_kind(0, Kind::line) && chart.layout(bounds));
  CHECK(chart.metrics().visible == 1 && !chart.metrics().vertices);
  CHECK(chart.viewport().show({12, 15}));
  PaintList list;
  const auto ink = [&](double x, double y, int radius = 2) {
    const auto& bmp = list.image_uploads()[0]->bitmap;
    const int cx = static_cast<int>(Scale(chart.viewport().visible()).unit(x) * bmp.width);
    const int cy = static_cast<int>((1 - Scale(chart.y_range()).unit(y)) * bmp.height);
    for (int j = cy - radius; j <= cy + radius; ++j)
      for (int i = cx - radius; i <= cx + radius; ++i)
        if (i >= 0 && j >= 0 && i < static_cast<int>(bmp.width) && j < static_cast<int>(bmp.height) &&
            bmp.pixels[j * bmp.stride + 4 * i + 3]) return true;
    return false;
  };
  for (const auto kind : {Kind::line, Kind::area, Kind::bars, Kind::scatter}) {
    chart.set_kind(0, kind);
    CHECK(chart.layout(bounds));
    list.clear();
    chart.paint(list, theme);
    CHECK(list.image_uploads().size() == 1);
    CHECK(ink(12, 3) && ink(13, 3) && ink(15, -2));
    CHECK(!ink(14, 0.5, 3)); // Never connect the gap.
    CHECK(ink(12.5, 3) == (kind == Kind::line || kind == Kind::area));
    CHECK(ink(12.5, 1) == (kind == Kind::area));
    CHECK(ink(15, -1) == (kind == Kind::bars));
  }
  CHECK(chart.set_kind(0, Kind::bars) && chart.viewport().show({12, 13}));
  CHECK(chart.layout(bounds) && chart.y_range().low <= 0);
  CHECK(chart.set_kind(0, Kind::line) && chart.layout(bounds));
  CHECK(chart.y_range().low < 3 && chart.y_range().high > 3);
  return 0;
}
