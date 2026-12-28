#pragma once

#include "cgpui/scene3d/view.hpp"

#include <array>
#include <cstddef>

namespace cgpui::scene3d {

namespace detail {
std::array<float, 16> projection(Orbit camera, float aspect);
} // namespace detail

struct SceneView::State {
  struct Drag {
    ElementId owner;
    Point start;
    Orbit saved;
    bool moved = false;
    bool retired = false;
  };

  ImageAssetId image;
  ElementId element{};
  Rect bounds{};
  DpiScale scale{};
  float aspect = 1;
  Orbit camera;
  std::shared_ptr<const ScenePass> pass;
  PreparedModel::Handle model;
  std::optional<std::size_t> selected_index;
  std::optional<Drag> drag;
  bool preedit = false;

  bool update_camera(Orbit next, float ratio);
  std::optional<std::size_t> pick_index(Point point) const;
  bool keyboard(const KeyboardKey& key, bool focused);
};

} // namespace cgpui::scene3d
