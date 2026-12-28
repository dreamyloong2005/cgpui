#pragma once

#include "cgpui/renderer/planning/glyph_geometry.hpp"
#include "cgpui/renderer/renderer_frame_pixels.hpp"
#include "cgpui/renderer/text/text_measurement.hpp"

#include <algorithm>
#include <array>
#include <cmath>
#include <cstdint>
#include <iostream>
#include <vector>

namespace markdown_probe {

// Generate four references with independent, single-font shaping. Compare
// only the interior of "Beacon": never the caret, selection edges or the
// shifted suffix. The template is coverage, not a screenshot or RGB color.
class InlineFacePixels {
 public:
  static bool matches(const cgpui::RendererFramePixels& image, cgpui::Point origin,
                      const cgpui::FontDescriptor& base, cgpui::DpiScale scale, std::size_t step) {
    using namespace cgpui;
    const auto prefix = measure_text("Dawn watch at ", base, 14, scale);
    origin.x += prefix.logical_size.width;
    const auto s = scale.value;
    const int x = static_cast<int>(std::ceil((origin.x + 3) * s));
    const int y = static_cast<int>(std::ceil((origin.y + 1) * s));
    InlineFacePixels patch{x, y, static_cast<int>(std::floor((origin.x + 38) * s)) - x,
                                 static_cast<int>(std::floor((origin.y + 17) * s)) - y};
    if (step >= 4 || !patch.read(image)) return false;
    std::array<double, 4> score{};
    bool clear = false;
    unsigned simulated = 0;
    for (std::size_t i = 0; i < score.size(); ++i) {
      auto font = base;
      if (i == 0 || i == 1) font.weight = font_weight_bold;
      if (i == 1 || i == 2) font.style = FontStyle::italic;
      const auto run = shape_text("Beacon Point", font, 14, scale);
      if (run.used_backend == TextShapingBackend::deterministic_fallback ||
          run.glyphs.empty() || !run.missing_glyphs.empty() || run.total_advance < 44) return false;
      TextDraw draw;
      draw.glyphs = text_glyph_paint_metadata(run, origin);
      for (auto& glyph : draw.glyphs) {
        if (glyph.key.synthetic_bold || glyph.key.synthetic_oblique) simulated |= 1U << i;
        glyph.device_baseline = std::max(glyph.device_baseline, prefix.line_metrics.baseline * s);
      }
      GlyphCache cache;
      const auto quads = build_textured_glyph_quads(draw, cache);
      if (cache.rasterization_error() || quads.size() != draw.glyphs.size()) return false;
      std::vector<double> alpha(patch.pixels_.size());
      for (const auto& quad : quads)
        if (!patch.stamp(quad, cache, alpha)) return false;
      score[i] = patch.correlation(alpha);
      if (step == i) clear = patch.clear_background(alpha);
    }
    std::cout << "markdown.inline.face step=" << step << " bold=" << score[0]
              << " bold_italic=" << score[1] << " italic=" << score[2] << " regular=" << score[3]
              << " simulation_mask=" << simulated << " clear=" << clear << '\n';
    for (std::size_t i = 0; i < score.size(); ++i)
      if (i != step && score[step] < score[i] + .015) return false;
    return clear && score[step] >= .90;
  }

 private:
  int x_, y_, width_, height_;
  std::vector<std::array<std::uint8_t, 4>> pixels_;

  InlineFacePixels(int x, int y, int w, int h) : x_(x), y_(y), width_(w), height_(h) {}

  bool read(const cgpui::RendererFramePixels& image) {
    if (x_ < 0 || y_ < 0 || width_ < 16 || height_ < 8) return false;
    for (int y = 0; y < height_; ++y) {
      for (int x = 0; x < width_; ++x) {
        const auto pixel = image.pixel_rgba8(static_cast<unsigned>(x_ + x), static_cast<unsigned>(y_ + y));
        if (!pixel) return false;
        pixels_.push_back(*pixel);
      }
    }
    return true;
  }

  bool stamp(const cgpui::TexturedGlyphQuad& quad, const cgpui::GlyphCache& cache,
             std::vector<double>& alpha) const {
    const auto uploads = cache.upload_records();
    const auto found = std::ranges::find_if(uploads, [&](const auto& item) {
      return item.page_index == quad.page_index && item.atlas_bounds.origin.x == quad.atlas_bounds.origin.x &&
             item.atlas_bounds.origin.y == quad.atlas_bounds.origin.y;
    });
    if (found == uploads.end()) return false;
    const int left = static_cast<int>(std::lround(quad.device_bounds.origin.x)) - x_;
    const int top = static_cast<int>(std::lround(quad.device_bounds.origin.y)) - y_;
    for (unsigned row = 0; row < found->height; ++row) {
      const int y = top + static_cast<int>(row);
      if (y < 0 || y >= height_) continue;
      for (unsigned col = 0; col < found->width; ++col) {
        const int x = left + static_cast<int>(col);
        if (x < 0 || x >= width_) continue;
        auto& a = alpha[y * width_ + x];
        a += (1 - a) * found->alpha[row * found->stride + col] / 255.;
      }
    }
    return true;
  }

  // A real italic face plus the old underline is still wrong. Check that
  // no horizontal stroke crosses the template's clear background pixels.
  bool clear_background(const std::vector<double>& alpha) const {
    for (unsigned c = 0; c < 3; ++c) {
      std::vector<int> background;
      for (std::size_t i = 0; i < alpha.size(); ++i)
        if (alpha[i] == 0) background.push_back(pixels_[i][c]);
      if (background.empty()) return false;
      std::ranges::sort(background);
      const int wash = background[background.size() / 2];
      for (int y = 0; y < height_; ++y) {
        int changed = 0;
        for (int x = 0; x < width_; ++x) {
          const auto at = y * width_ + x;
          if (alpha[at] == 0 && std::abs(pixels_[at][c] - wash) >= 12) ++changed;
        }
        if (changed > width_ / 2) return false;
      }
    }
    return true;
  }

  // Remove each channel's mean to cancel the selection wash. Normalizing
  // the covariance vector also cancels ink color and contrast, so simply
  // changing the accent cannot change the winning face.
  double correlation(const std::vector<double>& alpha) const {
    const auto n = static_cast<double>(alpha.size());
    double sum = 0, square = 0, rgb_square = 0;
    std::array<double, 3> rgb{}, product{};
    for (std::size_t i = 0; i < alpha.size(); ++i) {
      sum += alpha[i];
      square += alpha[i] * alpha[i];
      for (unsigned c = 0; c < 3; ++c) {
        const double value = pixels_[i][c];
        rgb[c] += value;
        rgb_square += value * value;
        product[c] += value * alpha[i];
      }
    }
    double covariance = 0;
    for (unsigned c = 0; c < 3; ++c) {
      rgb_square -= rgb[c] * rgb[c] / n;
      const auto centered = product[c] - rgb[c] * sum / n;
      covariance += centered * centered;
    }
    const auto variance = square - sum * sum / n;
    if (variance <= 0 || rgb_square <= 9 * n) return 0;
    return std::sqrt(covariance / (variance * rgb_square));
  }
};

} // namespace markdown_probe
