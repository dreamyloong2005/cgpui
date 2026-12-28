#pragma once

#include "grid_wpt_protocol.hpp"
#include "cgpui/ui/element_image_nodes.hpp"
#include "cgpui/ui/element_style_nodes.hpp"
#include "cgpui/ui/paint.hpp"

#include <cmath>
#include <cstdint>
#include <map>
#include <optional>
#include <utility>

namespace grid_wpt {

inline bool is_image_box(const Box& b) {
  const auto it = b.values.lower_bound("image_");
  return it != b.values.end() && it->first.starts_with("image_");
}

inline const cgpui::Style& measured_style(const cgpui::Element& e) {
  if (const auto* s = dynamic_cast<const cgpui::StyledElement*>(&e)) return s->style();
  if (const auto* i = dynamic_cast<const cgpui::ImageElement*>(&e)) return i->style_state().base;
  throw std::runtime_error("unsupported native box");
}

// Uninitialized canvas bitmaps are transparent. PNGs are opaque RGB or tagged by request ID.
class Images {
 public:
  cgpui::AnyElement make(const Box& b, cgpui::Style style, bool painting) {
    using namespace cgpui;
    if (b.values.contains("child_count") || b.values.contains("max_content"))
      throw std::runtime_error("image cannot contain text or grid children");
    for (const auto& [name, value] : b.values) {
      if (name == "image_canvas" && value == 1) continue;
      if (name == "image_texels" && painting && value == 1 && !b.get("image_canvas")) continue;
      if (name.starts_with("image_") && name != "image_width" && name != "image_height" &&
          !(painting && !b.get("image_canvas") &&
            (name == "image_r" || name == "image_g" || name == "image_b")))
        throw std::runtime_error("unsupported image data");
    }
    const auto field = [&](const char* name, int minimum, int maximum) {
      const float v = b.get(name, -1);
      if (!(v >= minimum && v <= maximum && v == std::floor(v)))
        throw std::runtime_error(std::string("invalid or missing ") + name);
      return static_cast<std::uint32_t>(v);
    };
    const auto w = field("image_width", 1, 65535), h = field("image_height", 1, 65535);
    ImageAssetDescriptor asset{.id = {++next_},
        .logical_size = {static_cast<float>(w), static_cast<float>(h)},
        .pixel_width = w, .pixel_height = h, .stride = w * 4,
        .byte_size = static_cast<std::size_t>(w) * h * 4};
    if (painting) {
      std::optional<Color> color;
      if (b.get("image_canvas")) color = Color{.a = 0};
      else if (!b.get("image_texels"))
        color = rgb(field("image_r", 0, 255), field("image_g", 0, 255), field("image_b", 0, 255));
      else if (w * h > 4096 || b.values.contains("image_r") || b.values.contains("image_g") ||
               b.values.contains("image_b")) throw std::runtime_error("invalid image samples");
      colors_.emplace(asset.id.value, Entry{asset, color});
    }
    return std::make_unique<ImageElement>(ImageElementKind::image, image_source(asset),
                                          StyleState{.base = std::move(style)});
  }
  std::optional<cgpui::Color> color(const cgpui::ImagePaint& image) const {
    const auto found = colors_.find(image.asset.id.value);
    if (image.tint || image.source_rect || found == colors_.end())
      throw std::runtime_error("unverified or modified image paint");
    const auto& a = found->second.asset;
    const auto& b = image.asset;
    if (a.pixel_width != b.pixel_width || a.pixel_height != b.pixel_height ||
        a.logical_size.width != b.logical_size.width || a.logical_size.height != b.logical_size.height ||
        a.format != b.format || a.stride != b.stride || a.byte_size != b.byte_size)
      throw std::runtime_error("image descriptor changed during paint");
    return found->second.color;
  }

 private:
  struct Entry { cgpui::ImageAssetDescriptor asset; std::optional<cgpui::Color> color; };
  std::uint64_t next_ = 0;
  std::map<std::uint64_t, Entry> colors_;
};

} // namespace grid_wpt
