#include "notes.hpp"
#include "telemetry.hpp"

#include "cgpui/charts/chart.hpp"
#include "cgpui/markdown/editor.hpp"

#include <algorithm>
#include <array>
#include <iostream>

int main() {
  using namespace cgpui;
  using namespace cgpui::charts;
  Series series;
  Chart chart({1});
  markdown::Editor editor;
  const auto original = demo::notes();
  const auto& doc = editor.document();
  constexpr Rect bounds{{}, {1120, 502}};
  if (!demo::stream(series) || !editor.reset(original) || doc.blocks().size() != 10'000 ||
      !chart.add(series, "Latency", {1, 0, 0}) || !chart.layout(bounds)) return 1;

  // Each note covers 200 samples. Resolve the peak's source index, not its
  // position among the few thousand representatives in the overview.
  const auto overview = series.geometry(0, 999'999, chart.metrics().width);
  if (overview.vertices.empty()) return 2;
  const auto peak = std::ranges::max_element(overview.vertices, {},
      [](const Vertex& v) { return v.point.y; });
  if (peak->index != demo::spike || peak->point != series.at(peak->index)) return 3;
  const auto interval = peak->index / 200;
  const auto start = static_cast<double>(interval * 200);
  const Range detail{start, start + 199};
  if (!chart.viewport().show(detail) || !chart.layout(bounds) ||
      chart.metrics().visible != 200) return 4;
  const auto before = chart.metrics();
  const auto note = doc.blocks()[interval * 2];
  const auto text = "Peak at sample " + std::to_string(peak->index);
  if (!editor.select(note.begin, note.end - 1) || !editor.replace(text)) return 5;
  auto edited = original;
  edited.replace(note.begin, note.end - note.begin - 1, text);
  if (!demo::matches(doc, edited) || doc.parsed_blocks() > 3) return 6;

  // Keep the historical selection fixed while new data arrives.
  if (!series.append(std::array{Sample{1'000'000, 250}}) || !chart.layout(bounds) ||
      chart.viewport().visible() != detail || chart.metrics().queries != before.queries ||
      chart.metrics().builds != before.builds || chart.y_range().high >= 250) return 7;
  if (!editor.undo() || !demo::matches(doc, original) || !chart.viewport().reset() ||
      !chart.layout(bounds) || chart.metrics().visible != 1'000'001 ||
      chart.metrics().builds != before.builds + 1 || chart.y_range().high < 250) return 8;
  if (!editor.redo() || !demo::matches(doc, edited)) return 9;
  std::cout << "sdk_notebook_consumer: streaming chart and editable notes verified\n";
  return 0;
}
