#pragma once

#include "cgpui/scene3d/model.hpp"
#include "cgpui/renderer/renderer_types.hpp"
#include "cgpui/ui/widget_tree.hpp"

#include <cstdint>
#include <memory>
#include <optional>
#include <vector>

namespace cgpui::scene3d {

// Radians around the origin. The default eye is on +Z, with +Y up.
// Vertical field of view 45 degrees, near/far planes 0.05 and 200.
struct Orbit {
  float yaw = 0, pitch = 0, distance = 4;
};

// One UI thread, one distinct image ID per live view. No frame timer.
// After a programmatic change, the host should request a new render.
class SceneView {
 public:
  explicit SceneView(ImageAssetId image);
  ~SceneView();
  SceneView(const SceneView&) = delete;
  SceneView& operator=(const SceneView&) = delete;

  // Invalid input leaves the previous scene and selection untouched.
  bool set_meshes(std::vector<Mesh> meshes, Color clear = {0.04F, 0.06F, 0.1F, 1});
  // Applies the current camera and aspect without rebuilding the atlas.
  bool set_model(PreparedModel::Handle model);
  // Returns true when the camera changes. Yaw wraps, pitch clamps to
  // +/-1.55 and positive distance clamps to [0.25, 100].
  bool set_camera(Orbit camera);
  bool reset(); // Restore the default camera and clear selection.
  [[nodiscard]] Orbit camera() const;
  [[nodiscard]] std::optional<std::uint32_t> selected() const;
  // Hit-test the current logical viewport, nearest visible depth first.
  [[nodiscard]] std::optional<std::uint32_t> pick(Point window_point) const;

  bool layout(Rect bounds, DpiScale scale = {});
  [[nodiscard]] Rect bounds() const;
  [[nodiscard]] std::shared_ptr<const ScenePass> pass() const;
  bool paint(PaintList& list) const;
  void append_elements(WidgetTreeBuilder& builder, WidgetTreeBuilder::NodeHandle parent,
                       bool focus = false);
  EventResult handle_event(const PlatformEvent& event, const WindowRuntimeContext& cx);

 private:
  struct State;
  std::unique_ptr<State> state_;
};

} // namespace cgpui::scene3d
