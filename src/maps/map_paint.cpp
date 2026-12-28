#include "map_internal.hpp"
#include "cgpui/renderer/image_cache_age.hpp"

#include <algorithm>
#include <utility>

namespace cgpui::maps {

TileDraws Map::last_tile_draws() const { return state_->draws; }

Rect Map::State::credit_box() const {
  const auto [origin, size] = rendered.bounds();
  const auto width = std::min(size.width, 18 + 7.0F * static_cast<float>(credit.size()));
  return {{origin.x + size.width - width, origin.y + size.height - 23}, {width, 23}};
}

// Keep nearby levels visible during an asynchronous zoom. These are only
// already-uploaded cache entries and never count towards visible_ready().
void Map::State::fallback(PaintList& list, const TilePlacement& tile) {
  const auto [z, x, y] = tile.id;
  const auto [origin, size] = tile.bounds;
  for (unsigned d = 1; d <= z && d <= 3; ++d) {
    const auto parent = pool.find(key({z - d, x >> d, y >> d}));
    if (!parent) continue;
    const auto n = 1U << d;
    const float side = 256.0F / n;
    list.draw_image(tile.bounds, *parent, Rect{{(x % n) * side, (y % n) * side}, {side, side}});
    ++draws.fallback;
    return;
  }
  if (z == 20) return;
  const auto [p, viewport] = rendered.bounds();
  const auto w = size.width / 2, h = size.height / 2;
  for (unsigned j = 0; j < 2; ++j) for (unsigned i = 0; i < 2; ++i) {
    const Point at{origin.x + i * w, origin.y + j * h};
    if (const auto child = pool.find(key({z + 1, x * 2 + i, y * 2 + j}))) {
      list.draw_image({at, {w, h}}, *child);
      if (at.x + w > p.x && at.y + h > p.y && at.x < p.x + viewport.width && at.y < p.y + viewport.height)
        ++draws.fallback;
    }
  }
}

void Map::paint(PaintList& list, const WorkbenchTheme& theme) {
  auto& s = *state_;
  s.draws = {};
  if (!s.ready) return;
  const auto bounds = s.rendered.bounds();
  const auto [origin, size] = bounds;
  list.push_clip(bounds);
  list.fill_rect(bounds, theme.surface_alt);
  s.pool.flush(list);
  for (const auto& tile : s.tiles) {
    if (!tile.visible) continue;
    if (const auto image = s.pool.find(State::key(tile.id))) {
      list.draw_image(tile.bounds, *image);
      ++s.draws.exact;
    } else {
      list.fill_stroked_rounded_rect(tile.bounds, theme.surface, {}, theme.divider, 1);
      s.fallback(list, tile);
    }
  }
  if (std::exchange(s.pending, false) ||
      (!s.image.bitmap.pixels.empty() && image_cache_replay_due(s.overlay_paint_frame, s.layout_frame))) {
    list.invalidate_image(s.image.id);
    if (!s.image.bitmap.pixels.empty()) list.upload_image(s.image);
  }
  if (!s.image.bitmap.pixels.empty()) {
    list.draw_image(bounds, describe_image_asset(s.image));
    s.overlay_paint_frame = s.layout_frame;
  }
  // A label can lose collision placement. Mark every visible copy even
  // then, without invalidating the rasterized overlay or its tile cache.
  const OverlayItem* selected = nullptr;
  if (s.selection) for (const auto& item : s.layer.visible()) {
    if (item.id != s.selection) continue;
    selected = &item;
    const auto [p, box] = item.bounds;
    // Item bounds are already clipped. Keep the stroke itself visible
    // even when a single region covers the entire map.
    const Point start{std::max(origin.x, p.x - 3), std::max(origin.y, p.y - 3)};
    const Size extent{std::min(origin.x + size.width, p.x + box.width + 3) - start.x,
                      std::min(origin.y + size.height, p.y + box.height + 3) - start.y};
    list.stroke_rounded_rect({start, extent}, theme.accent, BorderRadii::all(4), 2);
  }
  for (const auto& label : s.layer.labels()) {
    const bool active = s.selection == label.id;
    const auto [p, box] = label.bounds;
    list.fill_rounded_rect(label.bounds, active ? theme.accent : theme.tooltip, BorderRadii::all(5));
    list.fill_text({{p.x + 7, p.y + 3}, {box.width - 11, 18}}, active ? theme.accent_text : theme.tooltip_text,
                   label.name, theme.font, 12);
  }
  const auto error = visible_error();
  if (!error.empty() || !visible_ready()) {
    const auto status = error.empty() ? "Loading tiles…" : "R to retry   /   " + error;
    const float w = std::min(size.width, error.empty() ? 116.0F : 460.0F);
    list.fill_rect({origin, {w, 24}}, theme.surface);
    list.fill_text({{origin.x + 8, origin.y + 3}, {w - 12, 20}}, theme.text, status, theme.font, 12);
  }
  if (selected) {
    const auto name = State::caption(*selected);
    const auto y = origin.y + size.height - 51;
    const float w = std::min(size.width, 28 + 9.0F * static_cast<float>(name.size()));
    list.fill_rect({{origin.x, y}, {w, 24}}, theme.accent);
    list.fill_text({{origin.x + 10, y + 3}, {w - 14, 20}}, theme.accent_text, name, theme.font, 12);
  }
  const auto [p, box] = s.credit_box();
  list.fill_rect({p, box}, theme.surface);
  list.fill_text({{p.x + 8, p.y + 3}, {box.width - 10, 19}}, theme.text, s.credit, theme.font, 12);
  list.pop_clip();
}

} // namespace cgpui::maps
