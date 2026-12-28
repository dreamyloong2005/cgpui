#include "chart_internal.hpp"

#include <algorithm>
#include <array>
#include <cstring>

namespace cgpui::charts {
namespace {

// The source is Batch's tightly packed RGBA bitmap. Keep one texture and
// one upload even when the changing horizontal scale moves every sample.
struct Strip {
  unsigned left, top, width, height, row;
  Rect bounds{};
};

class StripAtlas final : public detail::PlotPacker {
  static constexpr unsigned max_width = 512, max_height = 4096;
  std::array<Strip, 24> strips_{};
  unsigned count_ = 0;
  unsigned width_ = 0, height_ = 0;
  std::size_t generation_ = 0;
  ImageAsset atlas_{};

  bool plan(const DecodedImageBitmap& source, unsigned pitch) {
    static constexpr std::uint8_t zeros[max_width * 4]{};
    unsigned rows = 0;
    for (unsigned x = 0; x < width_; x += pitch - 2) {
      const auto w = std::min(pitch - 2, width_ - x);
      // A neighbour can contribute to the first/last half texel of
      // this strip under linear filtering, even if the strip is blank.
      const auto start = x ? x - 1 : 0;
      const auto end = std::min(x + w + 1, width_);
      const auto blank = [&](unsigned y) {
        const auto* row = source.pixels.data() + y * source.stride;
        return std::memcmp(row + 4 * start, zeros, 4 * (end - start)) == 0;
      };
      unsigned top = 0, bottom = height_;
      while (top < bottom && blank(top)) ++top;
      if (top == bottom) continue;
      while (blank(bottom - 1)) --bottom;
      if (top) --top;
      if (bottom < height_) ++bottom;
      if (count_ == strips_.size()) return false;
      strips_[count_++] = {x, top, w, bottom - top, rows + 1};
      rows += bottom - top + 2;
      // Include edge texels and unused space in the final column.
      if (rows > max_height || 4 * rows * pitch > 3 * width_ * height_) return false;
    }
    if (!count_) return false;
    auto& out = atlas_.bitmap;
    out.width = pitch;
    out.height = rows;
    out.stride = pitch * 4;
    out.pixels.resize(rows * out.stride);
    atlas_.logical_size = {static_cast<float>(pitch), static_cast<float>(rows)};
    return true;
  }

  void copy(const DecodedImageBitmap& source, Strip s) {
    auto& out = atlas_.bitmap;
    // One extra texel on all four sides. Clamp at the original plot
    // boundaries only, never at an interior seam in the texture.
    for (unsigned j = 0; j < s.height + 2; ++j) {
      const auto y = std::clamp(s.top + j, 1U, height_) - 1;
      const auto* row = source.pixels.data() + y * source.stride;
      auto* target = out.pixels.data() + (s.row - 1 + j) * out.stride;
      std::memcpy(target, row + (s.left ? s.left - 1 : 0) * 4, 4);
      std::memcpy(target + 4, row + s.left * 4, s.width * 4);
      std::memcpy(target + 4 + s.width * 4, row + std::min(s.left + s.width, width_ - 1) * 4, 4);
      const auto used = (s.width + 2) * 4;
      if (used < out.stride) std::memset(target + used, 0, out.stride - used);
    }
  }

  void build(const ImageAsset& image) {
    count_ = 0;
    width_ = image.bitmap.width;
    height_ = image.bitmap.height;
    unsigned pitch = 128; // Also keeps the row pitch a multiple of 256 bytes.
    while (pitch < max_width && width_ > 16 * (pitch - 2)) pitch *= 2;
    if (!plan(image.bitmap, pitch)) {
      count_ = 0;
      return;
    }
    atlas_.id = image.id;
    for (unsigned i = 0; i < count_; ++i) copy(image.bitmap, strips_[i]);
  }

  const ImageAsset* prepare(const ImageAsset& image, std::size_t generation, Rect plot, float dpi) override {
    if (generation != generation_) {
      build(image);
      generation_ = generation;
    }
    if (!count_) return nullptr;
    // Always map both edges from the current plot. A move or fractional
    // resize need not change the ceil-rounded physical raster dimensions.
    const auto x = [&](unsigned i) { return plot.origin.x + plot.size.width * (float(i) / width_); };
    const auto y = [&](unsigned j) { return plot.origin.y + plot.size.height * (float(j) / height_); };
    // Scale origin and extent separately like renderer_to_device_pixels.
    // Match the next strip's origin or the unsplit quad's outer edge.
    const auto align = [dpi](float origin, float end, float& extent) {
      const float start = origin * dpi;
      if (start + extent * dpi != end) extent = (end - start) / dpi;
      return start + extent * dpi == end;
    };
    for (unsigned i = 0; i < count_; ++i) {
      auto& s = strips_[i];
      const auto left = x(s.left), top = y(s.top);
      const auto right = s.left + s.width, bottom = s.top + s.height;
      float width = x(right) - left, height = y(bottom) - top;
      if (right == width_) {
        if (!align(left, plot.origin.x * dpi + plot.size.width * dpi, width)) return nullptr;
      } else if (i + 1 < count_ && right == strips_[i + 1].left) {
        if (!align(left, x(right) * dpi, width)) return nullptr;
      }
      if (bottom == height_ && !align(top, plot.origin.y * dpi + plot.size.height * dpi, height))
        return nullptr;
      if (!(width > 0 && height > 0)) return nullptr;
      s.bounds = {{left, top}, {width, height}};
    }
    return &atlas_;
  }

  void draw(PaintList& list) const override {
    const auto asset = describe_image_asset(atlas_);
    for (unsigned i = 0; i < count_; ++i) {
      const auto& s = strips_[i];
      list.draw_image(s.bounds, asset, Rect{{1, float(s.row)}, {float(s.width), float(s.height)}});
    }
  }
};

} // namespace

void Chart::set_compact_uploads(bool enabled) {
  if (enabled == bool(state_->packer)) return;
  state_->packer = enabled ? std::make_unique<StripAtlas>() : nullptr;
  request_upload();
}

} // namespace cgpui::charts
