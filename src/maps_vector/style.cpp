#include "style_internal.hpp"
#include "cgpui/core/utf8.hpp"

#include <algorithm>
#include <cmath>

namespace cgpui::maps::mvt {
namespace {

bool valid_color(Color c) {
  for (float v : {c.r, c.g, c.b, c.a})
    if (!(v >= 0 && v <= 1)) return false;
  return true;
}

bool valid_rule(const VectorRule& rule) {
  if (rule.layer.empty() || rule.layer.size() > 1024 || !utf8::single_line(rule.layer) ||
      rule.key.size() > 1024 || !utf8::single_line(rule.key) ||
      rule.value.size() > 4096 || !utf8::valid(rule.value) || (rule.key.empty() && !rule.value.empty()))
    return false;
  if (rule.shape != Shape::region && rule.shape != Shape::line && rule.shape != Shape::marker) return false;
  return rule.size > 0 && rule.size <= 64 && valid_color(rule.color) &&
         rule.min_zoom <= rule.max_zoom && rule.max_zoom <= 20;
}

bool matches(const VectorRule& rule, const Item& item) {
  if (rule.shape != item.shape || (rule.layer != "*" && rule.layer != item.layer)) return false;
  return rule.key.empty() || std::ranges::any_of(item.tags, [&](const Tag& tag) {
    return tag.key == rule.key && tag.value && *tag.value == rule.value;
  });
}

// Approximate raster work, not a byte or wall-time guarantee. Repeated large
// markers, long strokes and rings spanning the tile cost more than tiny paths.
// Count the gutter too, so clipping cannot hide expensive input geometry.
double cost(const VectorRule& rule, const std::vector<Point>& part) {
  if (rule.shape == Shape::marker) {
    const double side = 2.0 * rule.size + 2;
    return side * side * part.size();
  }
  auto low = part.front(), high = low;
  auto previous = rule.shape == Shape::line ? low : part.back();
  double length = 0;
  for (const auto p : part) {
    length += std::abs(p.x - previous.x) + std::abs(p.y - previous.y);
    previous = p;
    low = {std::min(low.x, p.x), std::min(low.y, p.y)};
    high = {std::max(high.x, p.x), std::max(high.y, p.y)};
  }
  if (rule.shape == Shape::region)
    return (high.x - low.x + 2.0) * (high.y - low.y + 2.0) + length;
  const double width = rule.size + 2.0;
  return width * (length + width * part.size());
}

// Preflight every matching pass before creating the canvas, then use the
// ordered plan without repeating filters or copying properties and paths.
std::expected<std::vector<Draw>, std::string>
plan(std::span<const Item> items, unsigned zoom, const VectorStyle& style, std::stop_token stop) {
  std::vector<Draw> result;
  std::size_t points = 0;
  double work = 0;
  for (const auto& rule : style.rules) {
    if (zoom < rule.min_zoom || zoom > rule.max_zoom || !rule.color.a) continue;
    for (const auto& item : items) {
      if (stop.stop_requested()) return std::unexpected("cancelled");
      if (!matches(rule, item)) continue;
      if (result.size() == 8192) return std::unexpected("MVT style budget exceeded");
      for (const auto& part : item.paths) {
        points += part.size();
        work += cost(rule, part);
        if (points > 65536 || work > 8 * 1024 * 1024) return std::unexpected("MVT style budget exceeded");
      }
      result.push_back({rule, item});
    }
  }
  return result;
}

} // namespace

bool valid_style(const VectorStyle& style) {
  return style.rules.size() <= 64 && valid_color(style.background) &&
         std::ranges::all_of(style.rules, valid_rule);
}

} // namespace cgpui::maps::mvt

namespace cgpui::maps {

std::expected<DecodedImageBitmap, std::string>
render_vector_tile(TileId id, std::span<const std::uint8_t> bytes,
                   const VectorStyle& style, std::stop_token stop) {
  if (stop.stop_requested()) return std::unexpected("cancelled");
  if (!id.valid()) return std::unexpected("invalid XYZ address");
  if (!mvt::valid_style(style)) return std::unexpected("invalid vector style");
  const auto items = mvt::decode(bytes, stop);
  if (!items) return std::unexpected(items.error());
  const auto draws = mvt::plan(*items, id.z, style, stop);
  if (!draws) return std::unexpected(draws.error());
  return mvt::paint(*draws, style.background, stop);
}

} // namespace cgpui::maps
