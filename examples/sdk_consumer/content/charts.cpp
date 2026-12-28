#include "telemetry.hpp"

#include "cgpui/charts/chart.hpp"
#include "cgpui/ui/paint.hpp"

#include <algorithm>
#include <iostream>

int main() {
  using namespace cgpui;
  using namespace cgpui::charts;
  Series series;
  Chart chart({1});
  constexpr Rect bounds{{}, {1120, 502}};
  if (!demo::stream(series) || !chart.add(series, "Latency", {1, 0, 0}) ||
      !chart.layout(bounds)) return 1;

  const auto view = chart.viewport().visible();
  const auto reduced = series.geometry(view.low, view.high, 1024);
  const auto full = series.geometry(view.low, view.high, 1024, Sampling::full);
  if (full.vertices.size() != series.size() - (demo::gap_end - demo::gap_begin) ||
      reduced.visible != series.size() || reduced.inspected >= full.inspected ||
      reduced.vertices.empty() || reduced.vertices.size() > 4096) return 2;
  const auto height = [](const Vertex& v) { return v.point.y; };
  const auto peak = std::ranges::max_element(reduced.vertices, {}, height);
  const auto expected = std::ranges::max_element(full.vertices, {}, height);
  const auto resumed = std::ranges::find(reduced.vertices, demo::gap_end, &Vertex::index);
  if (peak->index != demo::spike || peak->point != expected->point ||
      resumed == reduced.vertices.end() || !resumed->start) return 3;

  PaintList list;
  const auto theme = workbench_theme({});
  chart.paint(list, theme);
  const auto stats = chart.metrics();
  if (stats.vertices != reduced.vertices.size() || stats.builds != 1 || stats.uploads != 1 ||
      list.image_uploads().size() != 1) return 4;
  const auto& bitmap = list.image_uploads()[0]->bitmap;
  if (bitmap.width != 1024 || bitmap.height != 422) return 5;
  const auto ink = [&](double x, double y) {
    const int cx = static_cast<int>(Scale(view).unit(x) * bitmap.width);
    const int cy = static_cast<int>((1 - Scale(chart.y_range()).unit(y)) * bitmap.height);
    for (int j = cy - 2; j <= cy + 2; ++j)
      for (int i = cx - 2; i <= cx + 2; ++i)
        if (i >= 0 && j >= 0 && i < static_cast<int>(bitmap.width) &&
            j < static_cast<int>(bitmap.height) && bitmap.pixels.at(j * bitmap.stride + 4 * i + 3))
          return true;
    return false;
  };
  if (!ink(peak->point.x, peak->point.y) || !ink(290'000, 1) ||
      ink(310'000, 1) || !ink(330'000, 1)) return 6;

  list.clear();
  if (!chart.layout(bounds)) return 7;
  chart.paint(list, theme);
  if (!list.image_uploads().empty() || chart.metrics().queries != stats.queries ||
      chart.metrics().builds != stats.builds || chart.metrics().uploads != stats.uploads ||
      std::ranges::count(list.commands(), PaintCommandKind::image, &PaintCommand::kind) != 1)
    return 8;
  std::cout << "sdk_charts_consumer: 1000000 samples, spike, gap and cached frame verified\n";
  return 0;
}
