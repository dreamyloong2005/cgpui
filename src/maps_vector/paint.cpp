#include "style_internal.hpp"

#include <plutovg.h>

#include <memory>

namespace cgpui::maps::mvt {
namespace {

void color(plutovg_canvas_t* canvas, Color ink) {
  plutovg_canvas_set_rgba(canvas, ink.r, ink.g, ink.b, ink.a);
}

// One fill per feature: all polygon rings must share the same winding
// calculation. Each marker is a distinct disc, never joined to the next.
bool path(plutovg_canvas_t* canvas, const VectorRule& rule, const Item& item, std::stop_token stop) {
  color(canvas, rule.color);
  if (rule.shape == Shape::line) plutovg_canvas_set_line_width(canvas, rule.size);
  for (const auto& part : item.paths) {
    if (stop.stop_requested()) return false;
    if (rule.shape == Shape::marker) {
      for (const auto p : part) {
        if (stop.stop_requested()) return false;
        plutovg_canvas_circle(canvas, p.x, p.y, rule.size);
        plutovg_canvas_fill(canvas);
      }
    } else {
      plutovg_canvas_move_to(canvas, part.front().x, part.front().y);
      for (std::size_t i = 1; i < part.size(); ++i)
        plutovg_canvas_line_to(canvas, part[i].x, part[i].y);
      if (rule.shape == Shape::region) plutovg_canvas_close_path(canvas);
    }
  }
  if (rule.shape == Shape::region) plutovg_canvas_fill(canvas);
  if (rule.shape == Shape::line) plutovg_canvas_stroke(canvas);
  return true;
}

} // namespace

std::expected<DecodedImageBitmap, std::string>
paint(std::span<const Draw> draws, Color background, std::stop_token stop) {
  if (stop.stop_requested()) return std::unexpected("cancelled");
  DecodedImageBitmap out{256, 256, 1024, ImageFormat::rgba8_unorm, {}};
  out.pixels.resize(out.height * out.stride);
  std::unique_ptr<plutovg_surface_t, decltype(&plutovg_surface_destroy)> surface(
      plutovg_surface_create_for_data(out.pixels.data(), 256, 256, 1024), plutovg_surface_destroy);
  if (!surface) return std::unexpected("MVT surface unavailable");
  std::unique_ptr<plutovg_canvas_t, decltype(&plutovg_canvas_destroy)> canvas(
      plutovg_canvas_create(surface.get()), plutovg_canvas_destroy);
  if (!canvas) return std::unexpected("MVT canvas unavailable");
  color(canvas.get(), background);
  plutovg_canvas_paint(canvas.get());
  plutovg_canvas_set_fill_rule(canvas.get(), PLUTOVG_FILL_RULE_NON_ZERO);
  plutovg_canvas_set_line_join(canvas.get(), PLUTOVG_LINE_JOIN_ROUND);
  plutovg_canvas_set_line_cap(canvas.get(), PLUTOVG_LINE_CAP_ROUND);

  for (const auto& [rule, item] : draws)
    if (!path(canvas.get(), rule, item, stop)) return std::unexpected("cancelled");
  if (stop.stop_requested()) return std::unexpected("cancelled");
  // PlutoVG stores premultiplied ARGB. The image pool expects straight RGBA.
  plutovg_convert_argb_to_rgba(out.pixels.data(), out.pixels.data(), 256, 256, 1024);
  return out;
}

} // namespace cgpui::maps::mvt
