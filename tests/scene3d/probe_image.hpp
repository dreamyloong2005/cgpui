#pragma once

#include "cgpui/ui/observation/observer.hpp"

#include <array>
#include <cmath>

namespace lab::scene3d::probe {

using Pixel = std::array<std::uint8_t, 4>;

inline cgpui::Point offset(cgpui::Rect box, float x, float y) {
  return {box.origin.x + box.size.width / 2 + x * box.size.height,
          box.origin.y + (0.5F + y) * box.size.height};
}

inline bool close(Pixel a, Pixel b) {
  for (unsigned i = 0; i < 4; ++i)
    if (std::abs(int(a[i]) - int(b[i])) > 3) return false;
  return true;
}

class ProbeImage {
 public:
  explicit ProbeImage(const cgpui::CaptureTicket& t) : frame(t.frame()), image(t.pixels()) {}

  Pixel at(cgpui::Point p) const {
    if (!image || !frame || !image->valid() || frame->viewport.width <= 0 || frame->viewport.height <= 0 ||
        p.x < 0 || p.y < 0 || p.x >= frame->viewport.width || p.y >= frame->viewport.height) return {};
    return image->pixel_rgba8(static_cast<unsigned>(p.x * image->width / frame->viewport.width),
                              static_cast<unsigned>(p.y * image->height / frame->viewport.height)).value_or(Pixel{});
  }

 private:
  std::shared_ptr<const cgpui::FrameSample> frame;
  std::shared_ptr<const cgpui::RendererFramePixels> image;
};

} // namespace lab::scene3d::probe
