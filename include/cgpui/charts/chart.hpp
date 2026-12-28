#pragma once

#include "cgpui/charts/scale.hpp"
#include "cgpui/charts/market.hpp"
#include "cgpui/renderer/renderer_types.hpp"
#include "cgpui/ui/widget_tree.hpp"
#include "cgpui/ui/workbench_theme.hpp"

namespace cgpui::charts {

enum class Kind { line, area, bars, scatter };
enum class MarketStyle { candles, ohlc };

struct Hover {
  std::size_t series;
  std::size_t index;
  Sample point;
  std::optional<Candle> candle;
};

struct Metrics {
  // Current viewport, summed over enabled series. inspected describes the
  // queries that produced the cached geometry, not work repeated each frame.
  std::size_t visible = 0, inspected = 0, vertices = 0;
  // Cumulative source queries, rasterizations and requested image transfers.
  std::size_t queries = 0, builds = 0, uploads = 0, bytes = 0;
  std::size_t width = 0, height = 0; // Physical pixels.
};

// One chart per window, on the UI thread. Reserve a unique, nonzero image
// id. The source objects must stay at stable addresses and outlive the chart.
class Chart {
 public:
  explicit Chart(ImageAssetId image);
  ~Chart();
  Chart(const Chart&) = delete;
  Chart& operator=(const Chart&) = delete;

  // Up to four traces on a shared linear x/y scale. Non-finite y = gap.
  bool add(const SeriesSource& source, std::string name, Color color,
           Kind kind = Kind::line, bool enabled = true);
  bool add_market(const Market& source, std::string name, Color up, Color down,
                  MarketStyle style = MarketStyle::candles, bool enabled = true);
  bool toggle(std::size_t series);
  bool set_kind(std::size_t series, Kind kind);
  bool set_market_style(std::size_t series, MarketStyle style);
  void set_sampling(Sampling sampling);
  // A compact overview omits axes and legends. Drag horizontally to brush
  // a range, double click to clear. The host can link it to a detail view.
  void set_overview(bool compact);
  void set_selection(std::optional<Range> range);
  [[nodiscard]] std::optional<Range> selection() const;
  [[nodiscard]] bool enabled(std::size_t series) const;
  [[nodiscard]] Viewport& viewport();
  [[nodiscard]] const Viewport& viewport() const;
  [[nodiscard]] Range y_range() const;
  [[nodiscard]] Rect plot() const;
  [[nodiscard]] std::optional<Hover> hover() const;
  // When a host redirects focus during tree construction, retire only
  // the keyboard cursor before publishing this chart's accessibility value.
  void clear_keyboard_pick();
  [[nodiscard]] Metrics metrics() const;

  // Layout after changes and before building elements or painting. Minimum
  // 340 x 200 logical (32 x 16 compact). Invalid/oversize layouts suppress input.
  [[nodiscard]] bool layout(Rect bounds, DpiScale scale = {});
  void append_elements(WidgetTreeBuilder& builder, WidgetTreeBuilder::NodeHandle parent,
                       bool focus = false);
  [[nodiscard]] bool has_focus(const WindowRuntimeContext& cx) const;
  EventResult handle_event(const PlatformEvent& event, const WindowRuntimeContext& cx);
  // PaintList borrows the bitmap through submission. Requeue it after a
  // renderer reset without querying or rasterizing the sources again.
  void paint(PaintList& list, const WorkbenchTheme& theme);
  void request_upload();
  // Opt in between frames. Trade CPU packing and up to 24 image quads
  // for a smaller transfer on sparse plots. Dense plots use the full
  // bitmap. Metrics width/height remain the physical plot dimensions.
  void set_compact_uploads(bool enabled);

 private:
  struct State;
  std::shared_ptr<State> state_;
};

} // namespace cgpui::charts
