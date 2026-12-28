#pragma once

#include "cgpui/ui/element_image_nodes.hpp"
#include "cgpui/ui/paint.hpp"
#include "grid_wpt_protocol.hpp"

#include <cmath>
#include <iomanip>
#include <limits>

namespace grid_wpt {

// A single authenticated image on a transparent page. Report the actual
// unmodified image command and its source identity. No proxy RGB color.
inline cgpui::ImageAssetDescriptor bitmap_asset(const Request& r) {
  using namespace cgpui;
  const auto& b = r.boxes.front();
  if (r.kind != "reftest" || r.boxes.size() != 1 || b.css.size() != 64 ||
      b.css.find_first_not_of("0123456789abcdef") != std::string::npos)
    throw std::runtime_error("invalid bitmap identity");
  const auto dimension = [&](const char* key) {
    const float v = b.get(key);
    if (!(v > 0 && v <= 2048 && std::floor(v) == v))
      throw std::runtime_error("invalid bitmap dimension");
    return static_cast<std::uint32_t>(v);
  };
  const auto w = dimension("bitmap_width"), h = dimension("bitmap_height");
  return {.id={std::stoull(b.css.substr(0, 16), nullptr, 16)},
      .logical_size={static_cast<float>(w), static_cast<float>(h)},
      .pixel_width=w, .pixel_height=h, .stride=4*w, .byte_size=static_cast<std::size_t>(4*w)*h};
}

inline std::string bitmap_command(const Box& b, const cgpui::ImageAssetDescriptor& asset,
                                  const cgpui::PaintList& list) {
  using namespace cgpui;
  if (list.commands().size() != 1) throw std::runtime_error("missing or extra bitmap paint");
  const auto& cmd = list.commands().front();
  const auto& sample = cmd.image;
  const auto& a = sample.asset;
  if (cmd.kind != PaintCommandKind::image || a.id != asset.id ||
      a.pixel_width != asset.pixel_width || a.pixel_height != asset.pixel_height || a.stride != asset.stride ||
      a.format != asset.format || a.byte_size != asset.byte_size ||
      a.logical_size.width != asset.logical_size.width || a.logical_size.height != asset.logical_size.height ||
      sample.sampling != ImageSamplingMode::linear || sample.source_rect || sample.tint ||
      cmd.clip_rect || cmd.clip_stack.full_depth || cmd.metadata != PaintMetadata{} ||
      cmd.composition_stack.truncated)
    throw std::runtime_error("modified bitmap command");
  for (const auto& m : cmd.composition_stack.entries)
    if (m != PaintMetadata{}) throw std::runtime_error("composited bitmap command");
  const auto [origin, size] = sample.bounds;
  std::ostringstream out;
  out << std::setprecision(std::numeric_limits<float>::max_digits10) << b.css << ' '
      << origin.x << ' ' << origin.y << ' ' << size.width << ' ' << size.height;
  return out.str();
}

} // namespace grid_wpt
