#pragma once

#include "cgpui/charts/chart.hpp"
#include "cgpui/ui/observation/observer.hpp"
#include "cgpui/ui/runtime_context.hpp"

#include <algorithm>
#include <cmath>
#include <cstdint>
#include <iostream>
#include <memory>

namespace charts_compact {

// Compare the complete physical plot, not the legend, counters or controls.
// Only claim equivalence at integer pixel edges, without resampling either image.
class PlotCaptures {
 public:
  bool matches(const cgpui::FrameSample& frame, cgpui::Rect plot, const cgpui::charts::Metrics& m) {
    const auto scale = frame.scale.value;
    const auto x = plot.origin.x * scale, y = plot.origin.y * scale;
    if (!(scale > 0 && x >= 0 && y >= 0 && std::floor(x) == x && std::floor(y) == y &&
          m.width && m.height && plot.size.width * scale == m.width && plot.size.height * scale == m.height &&
          x + m.width <= 8192 && y + m.height <= 8192 &&
          x + m.width <= frame.viewport.width * scale && y + m.height <= frame.viewport.height * scale))
      return false;
    if (!width_) {
      left_ = static_cast<std::uint32_t>(x);
      top_ = static_cast<std::uint32_t>(y);
      width_ = static_cast<std::uint32_t>(m.width);
      height_ = static_cast<std::uint32_t>(m.height);
    }
    return left_ == x && top_ == y && width_ == m.width && height_ == m.height;
  }

  bool request(cgpui::FrameObserver& observer, const cgpui::ViewContext& cx, cgpui::FrameKey expected) {
    ticket_ = observer.request_capture(cx.runtime, cx.window_runtime_id);
    const auto id = ticket_.id();
    if (ticket_.status() != cgpui::CaptureStatus::pending || id.earliest != expected ||
        id.request <= id_.request || (id_.request && id.surface_epoch != id_.surface_epoch)) return false;
    id_ = id;
    return true;
  }

  bool read(const cgpui::FrameSample& frame, bool compact, bool appended, std::size_t points) {
    const auto image = ticket_.pixels();
    if (ticket_.status() != cgpui::CaptureStatus::ready || ticket_.id() != id_ ||
        id_.earliest != frame.key || ticket_.frame().get() != &frame || !image || !image->valid() ||
        image->width != frame.viewport.width * frame.scale.value ||
        image->height != frame.viewport.height * frame.scale.value ||
        left_ + width_ > image->width || top_ + height_ > image->height) return false;
    if (previous_ && (image->width != previous_->width || image->height != previous_->height ||
                      image->encoding != previous_->encoding)) return false;
    std::size_t ink = 0, differences = 0;
    int maximum = 0;
    std::uint32_t peak_x = 0, peak_y = 0;
    for (auto y = top_; y < top_ + height_; ++y) {
      for (auto x = left_; x < left_ + width_; ++x) {
        const auto pixel = image->pixel_rgba8(x, y);
        if (!pixel) return false;
        const auto [r, g, b, a] = *pixel;
        if (a && b > g + 25 && g > r + 12 && b > r + 65) ++ink;
        if (!previous_) continue;
        const auto old = previous_->pixel_rgba8(x, y);
        if (!old) return false;
        if (*old == *pixel) continue;
        ++differences;
        for (std::size_t c = 0; c < 4; ++c) {
          const auto delta = std::abs((*pixel)[c] - (*old)[c]);
          if (delta <= maximum) continue;
          maximum = delta;
          peak_x = x - left_;
          peak_y = y - top_;
        }
      }
    }
    std::cout << "charts.compact.capture sequence=" << frame.key.present_sequence
              << " ticket=" << id_.request << " compact=" << compact << " points=" << points
              << " comparison=" << (!previous_ ? "baseline" : appended ? "append" :
                                     previous_mode_ == compact ? "restore" : "toggle")
              << " pixels=" << width_ * height_ << " signal=" << ink << " changed=" << differences
              << " max_rgba_delta=" << maximum << " peak_xy=" << peak_x << ',' << peak_y << '\n';
    // The append is a positive control: identical cached output is not sufficient.
    if (ink < width_ / 2 || (appended ? differences < width_ : differences != 0)) return false;
    previous_ = image;
    previous_mode_ = compact;
    ticket_ = {};
    return true;
  }

 private:
  cgpui::CaptureTicket ticket_;
  cgpui::CaptureId id_;
  std::shared_ptr<const cgpui::RendererFramePixels> previous_;
  bool previous_mode_ = false;
  std::uint32_t left_ = 0, top_ = 0, width_ = 0, height_ = 0;
};

} // namespace charts_compact
