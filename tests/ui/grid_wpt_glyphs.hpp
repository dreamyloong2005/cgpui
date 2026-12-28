#pragma once
#include "grid_wpt_protocol.hpp"
#include "grid_wpt_sideways.hpp"
#include "cgpui/renderer/planning/clip_scissor.hpp"
#include "cgpui/renderer/planning/glyph_geometry.hpp"
#include "cgpui/ui/paint.hpp"

#include <algorithm>
#include <cmath>
#include <optional>

namespace grid_wpt {

inline void clip_mask(cgpui::Rect bounds, std::string& alpha, cgpui::Rect clip) {
  const auto [origin, size] = clip;
  for (float n : {origin.x, origin.y, size.width, size.height, bounds.origin.x, bounds.origin.y})
    if (!std::isfinite(n)) throw std::runtime_error("nonfinite glyph clip");
  for (float n : {bounds.origin.x, bounds.origin.y, bounds.size.width, bounds.size.height})
    if (!std::isfinite(n) || n != std::floor(n)) throw std::runtime_error("fractional glyph quad");
  const auto [w, h] = bounds.size;
  if (!(w >= 1 && w <= 256 && h >= 1 && h <= 256 && size.width >= 0 && size.height >= 0) ||
      alpha.size() != static_cast<std::size_t>(w*h))
    throw std::runtime_error("invalid glyph clip");
  // Translate by an integral number of pixels. The renderer, not the
  // reftest adapter, chooses the scissor for a fractional clip boundary.
  clip.origin.x -= bounds.origin.x;
  clip.origin.y -= bounds.origin.y;
  const auto width = static_cast<std::uint32_t>(w);
  const auto resolved = cgpui::resolve_clip_stack_scissor({width, static_cast<std::uint32_t>(h)}, clip, {});
  const auto& s = resolved.scissor;
  for (std::size_t i = 0; i < alpha.size(); ++i) {
    const auto x = i % width, y = i / width;
    if (!resolved.visible || x < static_cast<unsigned>(s.x) || y < static_cast<unsigned>(s.y) ||
        x >= s.x + s.width || y >= s.y + s.height)
      alpha[i] = '\0';
  }
}

// Reuse renderer placement, subpixel buckets and the actual atlas upload.
// Emit the coverage mask in paint order, not a rectangle around the text.
inline void paint_glyphs(std::ostream& out, const cgpui::TextPaint& text, cgpui::GlyphCache& cache,
                         bool sideways = false, std::optional<cgpui::Rect> clip = {}) {
  using namespace cgpui;
  if (text.glyphs.empty() || text.glyphs.size() > 256 || text.scale.value != 1 ||
      text.byte_length != text.content.size() || !text.rich_text_runs.empty() ||
      !text.rich_text_inline_images.empty() || text.color.a != 1)
    throw std::runtime_error("unsupported native label paint");
  const auto quads = build_textured_glyph_quads(TextDraw{
      .bounds = text.bounds, .color = text.color, .font = text.font, .content = text.content,
      .byte_length = text.byte_length, .font_size = text.font_size, .scale = text.scale,
      .device_font_size = text.device_font_size, .glyphs = text.glyphs, .lines = text.lines}, cache);
  if (cache.rasterization_error() || quads.size() != text.glyphs.size())
    throw std::runtime_error("native glyph rasterization failed");
  out << "G " << encode(text.content) << ' ' << quads.size();
  const auto records = cache.upload_records();
  bool ink = false;
  for (const auto& q : quads) {
    const auto upload = std::find_if(records.begin(), records.end(), [&](const auto& r) {
      const auto& a = r.atlas_bounds;
      const auto& b = q.atlas_bounds;
      return r.page_index == q.page_index && a.origin.x == b.origin.x && a.origin.y == b.origin.y &&
             a.size.width == b.size.width && a.size.height == b.size.height;
    });
    if (upload == records.end() || upload->width != q.device_bounds.size.width ||
        upload->height != q.device_bounds.size.height || upload->width > 256 || upload->height > 256 ||
        upload->stride < upload->width || upload->alpha.size() < upload->stride * upload->height)
      throw std::runtime_error("missing or invalid native glyph mask");
    const auto& u = *upload;
    std::string alpha;
    for (std::size_t i = 0; i < u.height; ++i)
      alpha.append(reinterpret_cast<const char*>(u.alpha.data() + i * u.stride), u.width);
    auto bounds = q.device_bounds;
    if (sideways) rotate_mask(bounds, alpha);
    if (clip) clip_mask(bounds, alpha, *clip);
    ink |= alpha.find_first_not_of('\0') != std::string::npos;
    const auto& p = bounds.origin;
    out << ' ' << p.x << ' ' << p.y << ' ' << bounds.size.width << ' ' << bounds.size.height
        << ' ' << std::lround(q.color.r * 255) << ' ' << std::lround(q.color.g * 255)
        << ' ' << std::lround(q.color.b * 255) << ' ' << encode(alpha);
  }
  if (!ink) throw std::runtime_error("empty native glyph coverage");
}

} // namespace grid_wpt
