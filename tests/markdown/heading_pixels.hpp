#pragma once

#include "cgpui/ui/window_runtime.hpp"
#include "cgpui/ui/observation/observer.hpp"
#include "../support/native_probe_surface.hpp"

#include <algorithm>
#include <array>
#include <cmath>
#include <cstdint>
#include <iostream>
#include <vector>

namespace markdown_probe {

// Compare the same glyphs, never the different source markers. Compare
// exact colors only within a focus group: F6 changes selection opacity.
class HeadingPixels {
 public:
  void begin(cgpui::FrameObserver& observer, const cgpui::FrameSample& frame) {
    observer_ = &observer;
    device_ = frame.backend;
    scale_ = frame.scale.value;
    viewport_ = frame.viewport;
  }

  bool request(const cgpui::ViewContext& cx) {
    ticket_ = observer_->request_capture(cx.runtime, cx.window_runtime_id);
    return ticket_.status() == cgpui::CaptureStatus::pending;
  }

  bool check(const cgpui::FrameSample& frame, cgpui::Rect pane, bool preview, std::size_t applied) {
    const auto image = ticket_.pixels();
    if (applied >= 3 || ticket_.status() != cgpui::CaptureStatus::ready || !ticket_.frame() ||
        ticket_.frame()->key != frame.key || !image || !image->valid() ||
        !native_probe::same_device(device_, frame.backend) ||
        frame.backend.device_generation != device_.device_generation || frame.scale.value != scale_ ||
        frame.viewport.width != viewport_.width || frame.viewport.height != viewport_.height ||
        !(viewport_.width > 0 && viewport_.height > 0 && pane.size.width > 200)) return false;
    ticket_ = {};
    if (control_.empty()) {
      width_ = image->width;
      height_ = image->height;
      encoding_ = image->encoding;
    } else if (image->width != width_ || image->height != height_ || image->encoding != encoding_) {
      return false;
    }
    const auto sx = width_ / viewport_.width, sy = height_ / viewport_.height;
    const auto left = pane.origin.x + 12, top = pane.origin.y + 12;
    // Ignore the caret after "No" and stay inside the vertical highlight.
    // A straight selection edge has no vertical contrast; only count ink.
    const auto scan = [&](unsigned row, Strip& strip) {
      const auto y0 = top + row * 27;
      const auto end = left + (row ? 128.F : std::min(400.F, pane.size.width - 24));
      float right = 0;
      for (auto x = std::ceil((left + (row ? 8 : 48)) * sx); x < end * sx; ++x) {
        Pixel first{};
        const auto start = std::ceil((y0 + 3) * sy);
        for (auto y = start; y < (y0 + 17) * sy; ++y) {
          const auto pixel = image->pixel_rgba8(static_cast<unsigned>(x), static_cast<unsigned>(y));
          if (!pixel) return -1.F;
          if (y == start) first = *pixel;
          for (unsigned i = 0; i < 3; ++i)
            if (std::abs(int(first[i]) - int((*pixel)[i])) >= 12) right = x / sx - left;
          if (x < (left + 152) * sx) strip.push_back(*pixel);
        }
      }
      return right;
    };
    Strip title, control;
    const auto right = scan(0, title);
    if (right <= 152 || scan(5, control) <= 50) return false; // "Before departure"
    if (control_.empty()) control_ = control;
    if (control != control_) return false;
    auto& saved = titles_[preview][applied];
    auto& edges = edges_[preview];
    const bool repeat = !saved.empty();
    std::cout << "markdown.heading.pixels level=" << applied + 1 << " preview=" << preview
              << " ink_end=" << right << " repeat=" << repeat << " control=stable\n";
    if (repeat) return title == saved && right == edges[applied];
    for (std::size_t i = 0; i < 3; ++i) {
      const auto& other = titles_[preview][i];
      if (other.empty()) continue;
      if (other.size() != title.size() || (i < applied ? edges[i] - right : right - edges[i]) < 2)
        return false;
      unsigned changed = 0;
      for (std::size_t j = 0; j < title.size(); ++j) changed += title[j] != other[j];
      if (changed < 24) return false;
    }
    saved.swap(title);
    edges[applied] = right;
    return true;
  }

 private:
  using Pixel = std::array<std::uint8_t, 4>;
  using Strip = std::vector<Pixel>;
  Strip titles_[2][3], control_;
  float edges_[2][3]{}, scale_{};
  std::uint32_t width_{}, height_{};
  cgpui::RendererFramePixelEncoding encoding_{};
  cgpui::Size viewport_{};
  cgpui::RendererBackendInfo device_;
  cgpui::FrameObserver* observer_ = nullptr;
  cgpui::CaptureTicket ticket_;
};
} // namespace markdown_probe
