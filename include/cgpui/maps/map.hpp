#pragma once

#include "cgpui/maps/overlay.hpp"
#include "cgpui/maps/tiles.hpp"
#include "cgpui/resources/images.hpp"
#include "cgpui/ui/widget_tree.hpp"
#include "cgpui/ui/workbench_theme.hpp"

namespace cgpui::maps {

// Viewport-intersecting tile image commands in the last paint, not unique
// IDs or pixel coverage. Excludes overlays, text and solid placeholders.
struct TileDraws {
  std::size_t exact = 0, fallback = 0;
};

// One map per reserved image range in a window. The overlay uses first,
// followed by limits.slots tile IDs. Sources must provide a nonempty credit.
class Map {
 public:
  Map(ImageAssetId first, std::shared_ptr<const TileSource> source,
      resources::ImageLimits limits = {});
  ~Map();
  Map(const Map&) = delete;
  Map& operator=(const Map&) = delete;

  [[nodiscard]] MapCamera& camera();
  [[nodiscard]] const MapCamera& camera() const;
  [[nodiscard]] bool add(Feature feature);
  void clear_features();
  [[nodiscard]] std::optional<std::uint64_t> selected() const;
  [[nodiscard]] const std::string& attribution() const;
  [[nodiscard]] resources::ImageStats stats() const;
  [[nodiscard]] TileDraws last_tile_draws() const;
  // Only current visible tiles matter; a prefetch failure is not a map error.
  [[nodiscard]] std::string visible_error() const;
  [[nodiscard]] bool visible_ready() const;
  void retry();

  // Call during render. Home restores the camera of the first valid layout.
  // Minimum 220 x 120 logical. Returns false outside viewport/raster budgets.
  [[nodiscard]] bool layout(Rect bounds, const WindowRuntimeContext& cx);
  // Optional after layout. Only tiles, not the overlay, use this allowance.
  void reserve_uploads(resources::UploadBudget& remaining);
  void append_elements(WidgetTreeBuilder& builder, WidgetTreeBuilder::NodeHandle parent,
                       bool focus = false);
  EventResult handle_event(const PlatformEvent& event, const WindowRuntimeContext& cx);
  // Pixels are borrowed until submission. Requeue after a renderer reset.
  void paint(PaintList& list, const WorkbenchTheme& theme);
  void request_upload();

 private:
  struct State;
  std::shared_ptr<State> state_;
};

} // namespace cgpui::maps
