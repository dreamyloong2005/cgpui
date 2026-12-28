#include "preview_host.hpp"
#include "preview_controls.hpp"

namespace inspector {

void PreviewHost::expect_first(PreviewSeed seed) {
  expected_seed_ = seed;
  transfer_.paused = transfer_.staged = true;
}

void PreviewHost::observe_first(cgpui::WindowRuntimeId id) {
  if (!expected_seed_ || (id != a_ && id != b_)) return;
  auto& result = id == a_ ? first_a_ : first_b_;
  if (result.has_value()) return; // A later repaint cannot repair a bad first frame.
  const auto frame = observer_.latest(id);
  const auto& expected = id == a_ ? expected_seed_->a : expected_seed_->b;
  result = false;
  if (!frame || frame->key.present_sequence != 1 || frame->resource_revision != 0 ||
      progress_percent(*frame) != expected.percent) return;
  const auto controls = progress_controls(*frame);
  result = controls && !controls->container && controls->slider &&
           controls->slider->key == "demo/slider" && controls->slider->focused == expected.slider;
}

bool PreviewHost::restored() const {
  return !expected_seed_ || (first_a_.value_or(false) && first_b_.value_or(false));
}

} // namespace inspector
