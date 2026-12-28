#pragma once

#include "cgpui/renderer/scene_pass.hpp"
#include "cgpui/ui/view.hpp"

#include <array>
#include <utility>

namespace lab::scene3d::probe {

// Offscreen dimensions are explicit, independent of monitor scale. Alternating
// dual and single scenes must invalidate all target extents on both transitions.
class PressureView final : public cgpui::View {
 public:
  enum class Step { empty, pair, camera, reuse, shrink, replace };

  bool prepare(Step next) {
    step_ = next;
    switch (step_) {
      case Step::empty: scenes_ = {}; break;
      case Step::pair: scenes_ = {square(1024, 0), square(512, 1)}; break;
      case Step::camera: {
        auto camera = identity;
        camera[3] = .1f;
        for (auto& scene : scenes_) scene = scene->with_camera(camera).value_or(nullptr);
        break;
      }
      case Step::reuse: break;
      case Step::shrink: scenes_ = {square(512, 2), nullptr}; break;
      case Step::replace: scenes_ = {square(512, 0), nullptr}; break;
    }
    return step_ == Step::empty || (scenes_[0] && (!pair() || scenes_[1]));
  }

  void paint(cgpui::PaintList& list, cgpui::Size viewport) override {
    list.fill_rect({{}, viewport}, {0, 0, 0, 1});
    painted_ = true;
    for (unsigned i = 0; i < scenes_.size(); ++i) {
      if (!scenes_[i]) continue;
      // Pixel extents 1024, 768 or 512 for a 128x128 logical quad.
      const float scale = pair() ? (i == 0 ? 8.f : 6.f) : 4.f;
      if (!list.draw_scene({{16 + 144.f*i, 16}, {128, 128}}, {100u + i}, scenes_[i], {scale}))
        painted_ = false;
    }
  }

  bool submitted(std::size_t images) const {
    if (!painted_ || images != (step_ == Step::empty ? 0u : pair() ? 2u : 1u)) return false;
    const bool uploaded = step_ != Step::camera && step_ != Step::reuse;
    for (const auto& scene : scenes_) {
      if (!scene) continue;
      if (scene->renders() != 1 || scene->reuses() != unsigned(step_ == Step::reuse) ||
          scene->texture_uploads() != unsigned(uploaded)) return false;
    }
    return true;
  }

 private:
  using Pass = cgpui::ScenePass::Handle;
  static constexpr cgpui::ScenePass::Matrix identity{1,0,0,0, 0,1,0,0, 0,0,1,0, 0,0,0,1};
  Step step_ = Step::empty;
  std::array<Pass, 2> scenes_{};
  bool painted_ = false;

  bool pair() const {
    return step_ == Step::pair || step_ == Step::camera || step_ == Step::reuse;
  }

  static Pass square(unsigned edge, unsigned channel) {
    std::vector<std::uint8_t> bytes(edge * edge * 4, 255);
    for (std::size_t i = channel; i < bytes.size(); i += 4) bytes[i] = 60;
    auto texture = cgpui::SceneTexture::create(edge, edge, std::move(bytes));
    if (!texture) return {};
    std::vector<cgpui::SceneVertex> vertices;
    for (float v : {0.f, 1.f}) for (float u : {0.f, 1.f})
      vertices.push_back({{2*u - 1, 1 - 2*v, .5f}, {0,0,1}, {1,1,1}, {u,v}, 1});
    return cgpui::ScenePass::create(std::move(vertices), {0,1,2, 2,1,3}, identity,
        {0,0,0,1}, {*texture}).value_or(nullptr);
  }
};
} // namespace lab::scene3d::probe
