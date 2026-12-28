#pragma once

#include "../support/native_probe_surface.hpp"
#include "cgpui/renderer/text/text_measurement.hpp"
#include "cgpui/ui/observation/observer.hpp"
#include "cgpui/ui/window_runtime.hpp"

#include <algorithm>
#include <array>
#include <cmath>
#include <cstdint>
#include <iostream>
#include <string_view>
#include <vector>

namespace markdown_probe {

// Keep the same rectangle and focus. A strike changes neither font nor
// advance: the rule and the entire unselected column must stay identical.
class TableFormatPixels {
 public:
  static constexpr std::size_t captures = 7;

  void begin(cgpui::FrameObserver& observer, const cgpui::FrameSample& frame) {
    observer_ = &observer;
    device_ = frame.backend;
    viewport_ = frame.viewport;
    scale_ = frame.scale.value;
  }

  bool request(const cgpui::ViewContext& cx) {
    ticket_ = observer_->request_capture(cx.runtime, cx.window_runtime_id);
    return ticket_.status() == cgpui::CaptureStatus::pending;
  }

  bool check(const cgpui::ViewContext& cx, const cgpui::FrameSample& frame,
             cgpui::Rect pane, std::size_t step, bool struck) {
    const auto image = ticket_.pixels();
    if (ticket_.status() != cgpui::CaptureStatus::ready || !ticket_.frame() ||
        ticket_.frame()->key != frame.key || !image || !image->valid() ||
        !native_probe::same_device(device_, frame.backend) ||
        frame.backend.device_generation != device_.device_generation || frame.scale.value != scale_ ||
        frame.viewport.width != viewport_.width || frame.viewport.height != viewport_.height ||
        !(viewport_.width > 0 && viewport_.height > 0)) return false;
    ticket_ = {};
    if (!step) {
      width_ = image->width;
      height_ = image->height;
      encoding_ = image->encoding;
    } else if (image->width != width_ || image->height != height_ || image->encoding != encoding_) {
      return false;
    }
    const auto sx = width_ / viewport_.width, sy = height_ / viewport_.height;
    const auto font = cgpui::workbench_theme(cx.runtime.system_appearance()).font;
    const auto width = [&](std::string_view s) {
      return cgpui::measure_text(s, font, 14, frame.scale).logical_size.width;
    };
    // Independently locate the two column boundaries from the fixture.
    const auto split = 20 + std::max({36.F, width("Station"), width("East pier"), width("South buoy")});
    const auto end = split + 20 + std::max({36.F, width("Depth"), width("3.4 m"), width("8.1 m")});
    const auto last = end + 20 + std::max({36.F, width("Visibility"), width("Clear"), width("Haze")});
    if (last > pane.size.width - 24) return false;
    const auto baseline = cgpui::measure_text("Station", font, 14, frame.scale).line_metrics.baseline;
    const auto left = pane.origin.x + 12, top = pane.origin.y + 12;
    std::vector<Pixel> patch;
    std::array<unsigned, 6> changed{};
    for (unsigned i = 0; i < 4; ++i) {
      const auto y0 = top + (9 + i) * 27;
      for (auto y = std::ceil(y0 * sy); y < (y0 + 23) * sy; ++y) {
        for (auto x = std::ceil(left * sx); x < (left + last) * sx; ++x) {
          const auto pixel = image->pixel_rgba8(static_cast<unsigned>(x), static_cast<unsigned>(y));
          if (!pixel) return false;
          const auto at = patch.size();
          patch.push_back(*pixel);
          if (!struck) continue;
          if (at >= plain_.size()) return false;
          if (*pixel == plain_[at]) continue;
          const auto dy = y / sy - y0;
          if (i == 1 || x >= (left + end) * sx || dy < baseline - 7 || dy >= baseline - 1) return false;
          ++changed[(i ? i - 1 : 0) * 2 + (x >= (left + split) * sx)];
        }
      }
    }
    if (patch.empty()) return false;
    if (struck) {
      std::cout << "markdown.table.format.pixels step=" << step << " changed=";
      for (auto count : changed) std::cout << ' ' << count;
      std::cout << " rule=0 third_column=0\n";
      if (patch.size() != plain_.size() || std::ranges::min(changed) < 8) return false;
    }
    auto& reference = struck ? marked_ : plain_;
    if (step < 2) reference.swap(patch);
    else if (patch != reference) return false;
    if (step + 1 == captures) {
      std::vector<Pixel>{}.swap(plain_);
      std::vector<Pixel>{}.swap(marked_);
    }
    return true;
  }

 private:
  using Pixel = std::array<std::uint8_t, 4>;
  std::vector<Pixel> plain_, marked_;
  float scale_{};
  std::uint32_t width_{}, height_{};
  cgpui::Size viewport_{};
  cgpui::RendererFramePixelEncoding encoding_{};
  cgpui::RendererBackendInfo device_;
  cgpui::FrameObserver* observer_ = nullptr;
  cgpui::CaptureTicket ticket_;
};
} // namespace markdown_probe
