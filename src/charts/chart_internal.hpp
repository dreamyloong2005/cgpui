#pragma once

#include "cgpui/charts/chart.hpp"
#include "cgpui/ui/paint.hpp"
#include "market_internal.hpp"

namespace cgpui::charts::detail {

void paint_label(PaintList& list, Rect row, Color color, const FontDescriptor& font, float size,
                 std::string_view name, std::optional<std::size_t> index = {});

struct Trace {
  const SeriesSource* source;
  std::string name;
  Color color;
  Kind kind;
  bool enabled;
  Rect legend{};
  SeriesGeometry geometry{};
  Range view{};
  std::size_t pixels = 0, count = 0;
  std::uint64_t version = 0;
  Sampling sampling = Sampling::extrema;
  bool right_sealed = false;
  const MarketOps* market = nullptr;
  MarketGeometry prices{};
  Color down{};
  MarketStyle style = MarketStyle::candles;

  bool refresh(Range x, std::size_t width, Sampling mode);
};

struct Drag {
  float x;
  Range view;
  std::optional<Range> selection;
};

// Only the opt-in setter links the packer. The selected bitmap remains
// owned by this chart, just like the default full-resolution image.
struct PlotPacker {
  virtual ~PlotPacker() = default;
  virtual const ImageAsset* prepare(const ImageAsset& image, std::size_t generation, Rect plot, float dpi) = 0;
  virtual void draw(PaintList& list) const = 0;
};

} // namespace cgpui::charts::detail

namespace cgpui::charts {

struct Chart::State {
  std::vector<detail::Trace> traces;
  Viewport viewport;
  Range y;
  Sampling sampling = Sampling::extrema;
  Metrics stats;
  Rect bounds{}, plot{};
  float dpi = 1;
  ImageAsset image{};
  std::unique_ptr<detail::PlotPacker> packer;
  bool ready = false, dirty = true, pending = false;
  bool compact = false, using_atlas = false;
  bool brush_focused = false, brush_preedit = false;
  std::optional<Range> selection;
  ElementId element{};
  std::optional<detail::Drag> drag;
  std::optional<Point> pointer;
  std::optional<Hover> hover;
  bool keyboard_pick = false;

  bool toggle(std::size_t index);
  void query();
  bool rasterize();
  void pick();
  bool step_pick(unsigned key_code);
  bool step_brush(unsigned key_code);
  void clear_pick();
  std::string summary() const;
  void axes(PaintList& list, const WorkbenchTheme& theme) const;
  void tooltip(PaintList& list, const WorkbenchTheme& theme) const;
};

} // namespace cgpui::charts
