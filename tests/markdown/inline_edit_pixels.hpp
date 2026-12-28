#pragma once

#include "../support/native_probe_surface.hpp"
#include "cgpui/renderer/text/text_rich_text.hpp"
#include "cgpui/ui/observation/observer.hpp"
#include "cgpui/ui/window_runtime.hpp"
#include "inline_face_pixels.hpp"

#include <algorithm>
#include <array>
#include <cmath>
#include <cstdint>
#include <iostream>
#include <string_view>
#include <vector>

namespace markdown_probe {

// Seven captures with the same preview focus and selection. Compare four
// faces independently, then isolate a strike between identical bold rows.
class InlineEditPixels {
 public:
  static constexpr std::size_t captures = 7;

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

  bool check(const cgpui::ViewContext& cx, const cgpui::FrameSample& frame,
             cgpui::Rect pane, std::size_t step) {
    const auto image = ticket_.pixels();
    if (ticket_.status() != cgpui::CaptureStatus::ready || !ticket_.frame() ||
        ticket_.frame()->key != frame.key || !image || !image->valid() ||
        !native_probe::same_device(device_, frame.backend) ||
        frame.backend.device_generation != device_.device_generation || frame.scale.value != scale_ ||
        frame.viewport.width != viewport_.width || frame.viewport.height != viewport_.height ||
        !(viewport_.width > 0 && viewport_.height > 0 && pane.size.width > 250)) return false;
    ticket_ = {};
    if (!step) {
      width_ = image->width;
      height_ = image->height;
      encoding_ = image->encoding;
    } else if (image->width != width_ || image->height != height_ || image->encoding != encoding_) {
      return false;
    }
    const auto sx = width_ / viewport_.width, sy = height_ / viewport_.height;
    const auto left = pane.origin.x + 12, top = pane.origin.y + 12;
    const auto x0 = std::ceil(left * sx), x1 = std::ceil((left + pane.size.width - 24) * sx);
    const auto scan = [&](unsigned row, Strip& strip) {
      const auto y0 = top + row * 27;
      for (auto y = std::ceil(y0 * sy); y < (y0 + 24) * sy; ++y) {
        for (auto x = x0; x < x1; ++x) {
          const auto p = image->pixel_rgba8(static_cast<unsigned>(x), static_cast<unsigned>(y));
          if (!p) return false;
          strip.push_back(*p);
        }
      }
      return !strip.empty();
    };
    Strip control, target;
    if (!scan(0, control) || !scan(1, target)) return false;
    const auto theme = cgpui::workbench_theme(cx.runtime.system_appearance());
    if (step < 4 && !InlineFacePixels::matches(*image, {left, top + 27}, theme.font, frame.scale, step))
      return false;
    if (!step) {
      // Derive the strike span from the bold phrase, not regular advances.
      constexpr std::string_view text = "Dawn watch at Beacon Point · 06:40 local";
      const cgpui::RichTextRun runs[]{{text.find("Beacon"), text.find(" ·"),
                                       {.font_weight = cgpui::font_weight_bold}}};
      const auto line = cgpui::measure_rich_text(text, runs, theme.font, 14, frame.scale);
      for (const auto& c : line.grapheme_columns) {
        if (c.byte_start < text.find("Beacon")) start_ += c.advance;
        if (c.byte_start < text.find(" ·")) end_ += c.advance;
      }
      baseline_ = line.line_metrics.baseline;
      control_.swap(control);
      bold_.swap(target);
      return baseline_ > 0 && end_ > start_ + 30 && end_ < pane.size.width - 24 &&
             std::ranges::any_of(control_, [&](Pixel p) { return p != control_.front(); });
    }
    if (control_ != control || target.size() != bold_.size()) return false;
    if (step < 4) return true;
    if (step == 4 || step == 6) {
      if (target != bold_) return false;
      if (step + 1 == captures) {
        // Do not retain pixel strips during the following latency samples.
        Strip{}.swap(bold_);
        Strip{}.swap(control_);
      }
      return true;
    }
    if (step != 5) return false;
    const auto columns = static_cast<std::size_t>(x1 - x0);
    const auto span = (end_ - start_) * sx;
    float first = 24, last = -1;
    unsigned peak = 0;
    std::size_t best = 0;
    for (std::size_t row = 0; row < target.size(); row += columns) {
      unsigned changed = 0;
      for (std::size_t x = 0; x < columns; ++x) {
        if (target[row + x] == bold_[row + x]) continue;
        if (x < (start_ - 3) * sx || x > (end_ + 3) * sx) return false;
        ++changed;
      }
      if (!changed) continue;
      const auto y = (row / columns) / sy;
      first = std::min(first, y);
      last = y;
      if (changed > peak) { peak = changed; best = row; }
    }
    // Bold B and the caret can hide the entire start of the difference
    // strip. The opaque strike and glyphs use the same ink: require that
    // ink to be continuous across every interior pixel of the final row.
    const auto begin = static_cast<std::size_t>(std::ceil(start_ * sx)) + 2;
    const auto stop = static_cast<std::size_t>(end_ * sx) - 2;
    if (!peak || stop >= columns || begin >= stop) return false;
    int spread = 0;
    for (auto x = begin; x < stop; ++x)
      for (unsigned c = 0; c < 3; ++c)
        spread = std::max(spread, std::abs(target[best + x][c] - target[best + begin][c]));
    std::cout << "markdown.inline.pixels step=" << step << " strike=1"
              << " peak=" << peak << " width=" << span << " y=" << first << ".." << last
              << " interior=" << stop - begin << " spread=" << spread
              << " baseline=" << baseline_ << " control=stable\n";
    return peak >= span * .4F && last - first <= 3 &&
           first >= baseline_ - 7 && last < baseline_ - 1 && spread <= 3;
  }

 private:
  using Pixel = std::array<std::uint8_t, 4>;
  using Strip = std::vector<Pixel>;
  Strip control_, bold_;
  float scale_{}, start_{}, end_{}, baseline_{};
  std::uint32_t width_{}, height_{};
  cgpui::RendererFramePixelEncoding encoding_{};
  cgpui::Size viewport_{};
  cgpui::RendererBackendInfo device_;
  cgpui::FrameObserver* observer_ = nullptr;
  cgpui::CaptureTicket ticket_;
};

} // namespace markdown_probe
