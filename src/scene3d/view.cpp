#include "view_internal.hpp"
#include "cgpui/ui/paint.hpp"

#include <algorithm>
#include <cmath>
#include <numbers>
#include <utility>

namespace cgpui::scene3d {
namespace {

bool drawable(Rect bounds, DpiScale scale) {
  const auto [x, y] = bounds.origin;
  const auto [w, h] = bounds.size;
  const auto fits = [scale](float length) {
    const double pixels = std::ceil(static_cast<double>(length) * scale.value);
    return pixels >= 1 && pixels <= 4096;
  };
  return scale.value > 0 && fits(w) && fits(h) && std::isfinite(x + w) && x + w > x &&
         std::isfinite(y + h) && y + h > y && std::isfinite(w / h) && w / h > 0;
}

} // namespace

SceneView::SceneView(ImageAssetId image) : state_(std::make_unique<State>()) {
  state_->image = image;
}
SceneView::~SceneView() = default;
Orbit SceneView::camera() const { return state_->camera; }
Rect SceneView::bounds() const { return state_->bounds; }
std::shared_ptr<const ScenePass> SceneView::pass() const { return state_->pass; }
std::optional<std::uint32_t> SceneView::selected() const {
  if (const auto index = state_->selected_index) return state_->model->objects_[*index].id;
  return {};
}

bool SceneView::State::update_camera(Orbit next, float ratio) {
  if (!std::isfinite(next.yaw) || !std::isfinite(next.pitch) ||
      !std::isfinite(next.distance) || next.distance <= 0) return false;
  next.yaw = std::remainder(next.yaw, 2 * std::numbers::pi_v<float>);
  next.pitch = std::clamp(next.pitch, -1.55F, 1.55F);
  next.distance = std::clamp(next.distance, 0.25F, 100.0F);
  if (camera.yaw == next.yaw && camera.pitch == next.pitch &&
      camera.distance == next.distance && aspect == ratio) return false;
  if (pass) {
    auto changed = pass->with_camera(detail::projection(next, ratio));
    if (!changed) return false;
    pass = std::move(*changed);
  }
  camera = next;
  aspect = ratio;
  return true;
}

bool SceneView::set_camera(Orbit next) {
  auto& s = *state_;
  if (!s.update_camera(next, s.aspect)) return false;
  if (s.drag) s.drag->retired = true;
  return true;
}

bool SceneView::reset() {
  auto& s = *state_;
  if (s.drag) s.drag->retired = true;
  const bool clear = s.selected_index.has_value();
  s.selected_index.reset();
  return set_camera({}) || clear;
}

bool SceneView::layout(Rect bounds, DpiScale scale) {
  auto& s = *state_;
  if (s.image.value && drawable(bounds, scale)) {
    const float ratio = bounds.size.width / bounds.size.height;
    if (ratio == s.aspect || s.update_camera(s.camera, ratio)) {
      s.bounds = bounds;
      s.scale = scale;
      return s.pass != nullptr;
    }
  }
  s.bounds = {};
  s.preedit = false;
  if (s.drag) s.drag->retired = true;
  return false;
}

bool SceneView::paint(PaintList& list) const {
  const auto& s = *state_;
  return s.pass && s.bounds.size.width > 0 && list.draw_scene(s.bounds, s.image, s.pass, s.scale);
}

} // namespace cgpui::scene3d
