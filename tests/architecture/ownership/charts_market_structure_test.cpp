#include "inspector_structure.hpp"

int main() try {
  using inspector_guard::check;
  // The generic renderer must not give the linker a reference to the
  // optional market implementation, even when only layout is requested.
  const inspector_guard::Keys generic{
      "Chart::add_market(", "market_ops", "draw_market(", "Market::", "static_cast<const Market&>"};
  check("src/charts/chart.cpp", 125, {"Chart::add("}, generic);
  check("src/charts/chart_internal.hpp", 90, {"const MarketOps* market = nullptr"}, generic);
  check("src/charts/projection.cpp", 145, {"market->bars(*source,"}, generic);
  check("src/charts/pick.cpp", 80, {"market->candle(*trace.source,"}, generic);
  check("src/charts/keyboard_pick.cpp", 125, {"market->candle(*trace.source,"}, generic);
  check("src/charts/raster.cpp", 105, {"market->draw("}, generic);
  check("src/charts/market_internal.hpp", 40,
        {"struct MarketOps", "(*bars)", "(*candle)", "decltype(&draw_market) draw"},
        {"market_ops", "chart_internal.hpp", "std::function", "static_cast<const Market&>"});
  check("src/charts/chart_market.cpp", 65,
        {"constexpr detail::MarketOps market_ops", "Chart::add_market(", "Chart::set_market_style(",
         "trace.market = &market_ops", "static_cast<const Market&>(source)", ".draw = detail::draw_market"},
        {"std::function", "make_unique", "make_shared", "runtime_context", "examples/"});
  check("tests/charts/mcpp.toml", 70, {"market_binding_test.cpp"});
  check("tests/charts/market_binding_test.cpp", 145,
        {"chart.add_market(first,", "!chart.add_market(second,", "chart.add(first,", "bodies(false, true)",
         "picked(2, second.at(1), second.candle(1))", "picked(3, first.at(1), std::nullopt)", "chart.toggle(2)"},
        {"src/charts/"});
  check("scripts/ci/sdk_consumer_content.py", 70,
        {"_OPTIONAL_CHART_OBJECTS", "\"market\"", "\"chart_market\"", "\"market_raster\""});
  check("tests/ci/sdk_content_members_fixture_test.py", 90,
        {"\"market\"", "\"market_raster\"", "\"chart_market\"", "content_members("});
  return 0;
} catch (const std::exception& error) {
  std::cerr << error.what() << '\n';
  return 1;
}
