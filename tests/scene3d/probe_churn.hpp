#pragma once

#include "../../examples/scene3d/scene.hpp"
#include "probe_loop.hpp"
#include "cgpui/renderer/renderer_frame.hpp"
#include "cgpui/ui/runtime_context.hpp"

#include <iostream>

namespace lab::scene3d::probe {

// One warmup cycle, then 10 x (60 static UI repaints, 30 camera updates,
// 30 physical target replacements). No capture or image upload is requested.
class Churn {
 public:
  bool enabled = false;

  bool step(const cgpui::ViewContext& cx, Scene& scene) {
    const auto pass = scene.model.pass();
    const auto* stats = cx.renderer.last_frame_diagnostic_snapshot();
    if (!pass || !stats || stats->upload_bytes.image_byte_count ||
        !stats->dropped_resources.empty() || stats->submitted_draws.image_count != 1) return false;
    if (frame_) {
      if (change_) {
        if (!previous_.expired() || pass->renders() != 1 || pass->reuses()) return false;
        if (frame_ > cycle) ++renders_;
      } else {
        if (previous_.lock() != pass || pass->renders() != renders_before_ ||
            pass->reuses() != reuses_before_ + 1) return false;
        if (frame_ > cycle) ++reuses_;
      }
    }
    if (frame_ == 11 * cycle) {
      enabled = false;
      std::cout << "scene3d.churn warmup=120 frames=1200 renders=" << renders_ << " reuses=" << reuses_
                << " retired_snapshots=ok image_uploads=0 captures=0\n";
      return renders_ == 600 && reuses_ == 600;
    }
    previous_ = pass;
    renders_before_ = pass->renders();
    reuses_before_ = pass->reuses();
    const auto step = frame_++ % cycle;
    change_ = step >= 60;
    if (step >= 90) scene.inset = !scene.inset;
    else if (change_) {
      const float angle = step == 89 ? 0.F : (step - 59) * .025F;
      if (!scene.model.set_camera({.yaw = angle})) return false;
    }
    next_probe_frame(cx);
    return true;
  }

 private:
  static constexpr unsigned cycle = 120;
  unsigned frame_ = 0, renders_ = 0, reuses_ = 0;
  std::uint64_t renders_before_ = 0, reuses_before_ = 0;
  std::weak_ptr<const cgpui::ScenePass> previous_;
  bool change_ = false;
};

} // namespace lab::scene3d::probe
