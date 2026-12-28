#pragma once

#include "cgpui/maps/map.hpp"
#include "cgpui/ui/paint.hpp"
#include "cgpui/ui/runtime_ids.hpp"

namespace cgpui::maps {

struct Map::State {
  struct Drag {
    Point origin;
    MapCamera saved;
    bool moved = false;
  };

  std::shared_ptr<const TileSource> source;
  std::string credit;
  TilePolicy policy;
  resources::ImagePool pool;
  std::size_t capacity;
  MapCamera camera, rendered;
  std::optional<MapCamera> home;
  OverlayLayer layer;
  ImageAsset image{};
  WindowRuntimeId owner{};
  int layout_frame = 0, overlay_paint_frame = 0;
  float scale = 0;
  bool ready = false, dirty = true, pending = false;
  TileDraws draws;
  std::vector<TilePlacement> tiles;
  std::vector<resources::Demand> plan;
  std::optional<std::uint64_t> selection;
  std::uint64_t feature_epoch = 0;
  std::optional<Drag> drag;
  ElementId element{};
  bool preedit = false;

  State(ImageAssetId first, std::shared_ptr<const TileSource> provider, resources::ImageLimits limits);
  static resources::Key key(TileId id);
  bool refresh(Rect bounds, float dpi);
  void bind_owner(const WindowRuntimeContext& cx);
  bool plan_tiles();
  void schedule(const WindowRuntimeContext& cx);
  Rect credit_box() const;
  bool step_selection(bool reverse);
  static std::string caption(const OverlayItem& item);
  void fallback(PaintList& list, const TilePlacement& tile);
};

} // namespace cgpui::maps
