#include <algorithm>
#include <filesystem>
#include <fstream>
#include <iostream>
#include <iterator>
#include <stdexcept>
#include <string>

namespace {
std::string read(const std::string& path, int budget = 0) {
  std::ifstream file(std::filesystem::path(CGPUI_SOURCE_ROOT) / path);
  std::string value(std::istreambuf_iterator<char>{file}, {});
  if (value.empty() || (budget && std::ranges::count(value, '\n') + !value.ends_with('\n') > budget))
    throw std::runtime_error("missing or oversized: " + path);
  return value;
}

void independent(const std::string& file) {
  for (auto token : {"cgpui/ui/", "cgpui/renderer/", "cgpui/platform/", "charts/chart.hpp",
                     "chart_internal.hpp", "batch_internal.hpp"})
    if (file.contains(token)) throw std::runtime_error(std::string("chart data depends on ") + token);
}
} // namespace

int main() try {
  const auto root = read("mcpp.toml");
  for (const auto* path : {"packages/charts", "examples/charts", "tests/charts"})
    if (!root.contains(path)) return 1;
  for (const auto* name : {"core", "ui", "renderer", "app", "dock", "data_grid", "viewport", "dates"})
    if (read("packages/" + std::string(name) + "/mcpp.toml").contains("cgpui.charts")) return 2;
  const auto package = read("packages/charts/mcpp.toml");
  if (!package.contains("../../src/charts/*.cpp") || !package.contains("cgpui.ui") ||
      package.contains("cgpui.data-grid") || package.contains("cgpui.dock") ||
      package.contains("cgpui.markdown") || read("include/cgpui/prelude.hpp").contains("charts/") ||
      read("examples/component_lab/mcpp.toml").contains("cgpui.charts")) return 3;

  const auto checks = read("tests/header_cleanliness/mcpp.toml");
  const auto ci = read("scripts/ci/architecture-header-targets.txt");
  for (const std::string name : {"series", "scale", "market", "chart"}) {
    const auto path = "cgpui/charts/" + name + ".hpp";
    const auto leaf = read("include/" + path, 90);
    if (leaf.contains("internal.hpp") || leaf.contains("src/") ||
        leaf.contains(" { return ") || leaf.contains("windows.h")) return 4;
    if (name != "chart") independent(leaf);
    const auto test = "charts_" + name + "_header_cleanliness.cpp";
    if (!checks.contains(test) || !ci.contains(test) ||
        !read("tests/header_cleanliness/" + test, 5).contains(path)) return 5;
  }
  for (const std::string unit : {"series", "series_geometry", "scale", "viewport", "market",
                                 "market_raster", "chart", "projection", "raster", "paint", "compact_upload",
                                 "semantics", "input", "pick", "keyboard_pick", "keyboard_brush", "tick_label", "label"}) {
    const auto source = read("src/charts/" + unit + ".cpp", 165);
    if (source.contains("examples/") || source.contains("cgpui/prelude") ||
        source.contains("windows.h") || source.contains("data_grid/")) return 6;
    if (unit.starts_with("series") || unit == "scale" || unit == "viewport" ||
        unit == "market" || unit == "tick_label")
      independent(source);
    if (unit == "pick" && (!source.contains("Chart::State::pick(") || source.contains("runtime_context") ||
                           source.contains("WindowRuntimeContext") || source.contains("handle_event("))) return 13;
    if (unit == "input" && (!source.contains("Chart::handle_event(") || !source.contains("s.step_pick(") ||
                            !source.contains("s.step_brush(") || source.contains("State::step_brush(") ||
                            source.contains("State::pick(") || source.contains("State::step_pick("))) return 14;
    if (unit == "keyboard_brush" && (!source.contains("Chart::State::step_brush(") ||
        !source.contains("brush.set_domain(viewport.visible())") || source.contains("runtime_context") ||
        source.contains("WindowRuntimeContext") || source.contains("handle_event(") || source.contains("Market::") ||
        source.contains("viewport.pan(") || source.contains("viewport.zoom(") || source.contains("rasterize(") ||
        source.contains("source->") || source.contains("query("))) return 23;
    if (unit == "keyboard_pick" && (!source.contains("Chart::State::step_pick(") ||
        !source.contains("std::ranges::lower_bound(") || !source.contains("source->at(") ||
        !source.contains("market->candle(") || source.contains("runtime_context") ||
        source.contains("WindowRuntimeContext") || source.contains("handle_event(") ||
        source.contains("->geometry(") || source.contains("->bars(") || source.contains("rasterize("))) return 22;
    if (unit == "scale" && (source.contains("tick_label(") || source.contains("<charconv>"))) return 15;
    if (unit == "tick_label" && !source.contains("std::string tick_label(")) return 16;
    if (unit == "label" && (!source.contains("void paint_label(") || !source.contains("grapheme_columns") ||
                            !source.contains("modifier_at(") || !source.contains("paint_cell(list, cell") ||
                            source.contains("Chart::") || source.contains("WindowRuntimeContext"))) return 21;
    if (unit == "paint" && (!source.contains("detail::paint_label(") || source.contains("measure_text("))) return 21;
  }
  independent(read("src/charts/series_internal.hpp", 90));
  const auto compact = read("src/charts/compact_upload.cpp", 145);
  if (!compact.contains("Chart::set_compact_uploads(") || !compact.contains("detail::PlotPacker") ||
      !read("src/charts/paint.cpp").contains("packer->prepare(")) return 20;
  for (const std::string file : {"chart", "projection", "raster", "paint"}) {
    const auto source = read("src/charts/" + file + ".cpp");
    if (source.contains("StripAtlas") || source.contains("set_compact_uploads(")) return 20;
  }
  if (!read("src/charts/chart_internal.hpp", 90).contains("SeriesGeometry") ||
      !read("include/cgpui/raster/batch.hpp", 90).contains("DecodedImageBitmap") ||
      !read("src/charts/market_internal.hpp", 90).contains("MarketGeometry")) return 7;

  const auto example = read("examples/charts/mcpp.toml");
  if (!example.contains("targets.lab_charts]") || !example.contains("targets.lab_market]") ||
      !example.contains("cgpui.charts")) return 8;
  for (const std::string file : {"scene.cpp", "stream.cpp", "market_scene.cpp", "main.cpp",
                                 "market_main.cpp"})
    if (!example.contains('"' + file + '"') ||
        read("examples/charts/" + file, 165).contains("src/charts/")) return 9;
  const auto suite = read("tests/charts/mcpp.toml");
  const auto brush = read("tests/charts/keyboard_brush_test.cpp", 155);
  if (!suite.substr(suite.find("[test]")).contains("keyboard_brush_test.cpp") ||
      !brush.contains("accessibility_snapshot()") || !brush.contains("cached(initial)") ||
      !brush.contains("scene.advance()") || !brush.contains("DpiScale{2}") || brush.contains("src/charts/")) return 23;
  const auto keyboard = read("tests/charts/keyboard_pick_test.cpp", 160);
  if (!suite.substr(suite.find("[test]")).contains("keyboard_pick_test.cpp") ||
      !keyboard.contains("std::ranges::find(reduced.vertices, raw") || !keyboard.contains("picked(590'000)") ||
      !keyboard.contains("accessibility_snapshot()") || !keyboard.contains("cached(initial)") ||
      !keyboard.contains("w.dispatch_window_focus(false)") || keyboard.contains("src/charts/")) return 22;
  const auto labels = read("tests/charts/label_test.cpp", 165);
  if (!labels.contains("index_order(") || !labels.contains("device_origin.x") ||
      !labels.contains("accessibility_snapshot()") || labels.contains("src/charts/")) return 21;
  const auto transfer = read("tests/charts/transfer.cpp", 150);
  const auto view = read("tests/charts/transfer_view.hpp", 45);
  if (!view.contains("class TransferView") || view.contains("handle_event(") ||
      !transfer.contains("TransferView view") || !view.contains("chart.layout({})")) return 20;
  if (!suite.contains("targets.lab_charts_compact_pixels]") ||
      !suite.contains("main = \"compact_pixels.cpp\"") ||
      suite.substr(suite.find("[test]")).contains("compact_pixels.cpp") ||
      !read("tests/charts/compact_pixels.cpp", 165).contains("captures.read(") ||
      !read("tests/charts/compact_pixels.hpp", 120).contains("request_capture(") ||
      !read("tests/charts/compact_checks.hpp", 100).contains("output == full.pixels") ||
      !transfer.contains("set_compact_uploads(")) return 20;
  for (const std::string test : {"compact_upload_test.cpp", "compact_fallback_test.cpp"})
    if (!suite.substr(suite.find("[test]")).contains(test) ||
        !read("tests/charts/" + test, 125).contains("restore(")) return 20;
  if (!suite.contains("targets.lab_charts_transfer]") || !suite.contains("main = \"transfer.cpp\"") ||
      suite.substr(suite.find("[test]")).contains("\"transfer.cpp\"") ||
      !transfer.contains("set_ui_timing(true)") || !transfer.contains("request_upload()") ||
      !transfer.contains("transfer_report.hpp") || transfer.contains("request_capture(") ||
      !read("tests/charts/transfer_checks.hpp", 90).contains("native_plot_transfer.hpp") ||
      !read("tests/support/native_plot_transfer.hpp", 50).contains("bytes.image_byte_count == expected") ||
      !read("tests/charts/transfer_report.hpp", 90).contains("transfer_checks.hpp")) return 18;
  const auto pairs = read("scripts/dev/chart_pairs.py", 75);
  if (!pairs.contains("def interleave(") || pairs.contains("CGPUI_RENDERER")) return 19;
  const auto packing = read("scripts/dev/compare_chart_packing.py", 100);
  if (!pairs.contains("def interleave_modes(") || !packing.contains("with_session(") ||
      !packing.contains("require_same_work(") || !packing.contains("interleave_modes(") ||
      !read("tests/ci/chart_packing_fixture_test.py", 135).contains("compare_chart_packing")) return 19;
  if (!read("scripts/ci/windows_session.py", 45).contains("WTSQuerySessionInformationW") ||
      !read("scripts/ci/svg_windows.py").contains("from windows_session import session") ||
      !read("scripts/dev/compare_chart_transfer.py").contains("from windows_session import session") ||
      !read("tests/ci/chart_session_fixture_test.py", 95).contains("win32_session")) return 19;
  for (const std::string mode : {"cost", "transfer"}) {
    const auto samples = read("scripts/dev/chart_" + mode + "_samples.py", 145);
    const auto cli = read("scripts/dev/compare_chart_" + mode + ".py", 100);
    if (!samples.contains("def parse(") || samples.contains("subprocess") ||
        !cli.contains("interleave(") || !cli.contains("chart_" + mode + "_samples")) return 19;
    read("tests/ci/chart_" + mode + "_fixture_test.py", 165);
  }
  if (!suite.contains("targets.lab_charts_probe]") ||
      !suite.contains("targets.lab_charts_cost]") || !suite.contains("main = \"cost.cpp\"")) return 10;
  const auto storage = read("tests/charts/storage.cpp", 140);
  if (!suite.contains("targets.lab_charts_storage]") || !suite.contains("main = \"storage.cpp\"") ||
      suite.substr(suite.find("[test]")).contains("storage.cpp") ||
      !storage.contains("operator new(") || !storage.contains("rgba_fnv1a64=") ||
      storage.contains("cgpui/ui/") || storage.contains("create_renderer(")) return 10;
  const auto cost = read("tests/charts/cost.cpp", 155);
  if (cost.contains("create_renderer(") || !cost.contains("cost_checks.hpp") ||
      !cost.contains("cost_report.hpp") || !cost.contains("append_history") ||
      !cost.contains("append_follow") || !cost.contains("append_full") ||
      !read("tests/charts/cost_checks.hpp", 90).contains("image_uploads()") ||
      !read("tests/charts/cost_report.hpp", 90).contains("renderer=none")) return 17;
  for (const std::string file : {"series_test.cpp", "buckets_test.cpp", "scale_test.cpp",
                                 "batch_test.cpp", "chart_test.cpp", "input_test.cpp", "label_test.cpp",
                                 "projection_test.cpp", "market_test.cpp", "market_scene_test.cpp",
                                 "native.cpp", "coverage_test.cpp", "line_coverage_test.cpp", "transfer_test.cpp"}) {
    if (!suite.contains('"' + file + '"')) return 11;
    read("tests/charts/" + file);
  }
  return 0;
} catch (const std::exception& e) {
  std::cerr << e.what() << '\n';
  return 12;
}
