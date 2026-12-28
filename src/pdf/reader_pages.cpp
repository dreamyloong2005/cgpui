#include "reader_internal.hpp"
#include "cgpui/ui/runtime_context.hpp"

#include <algorithm>
#include <array>
#include <cmath>

namespace cgpui::pdf {
void Reader::State::plan(const WindowRuntimeContext& cx) {
  const auto pixels = [&](float length) {
    return static_cast<unsigned>(std::clamp(std::round(length * cx.scale.value), 1.0F, 8192.0F));
  };
  const detail::Raster spec{pixels(bounds.size.width), pixels(bounds.size.height), pixels(96),
                            view.zoom, view.rotation};
  const auto preview = detail::thumbnail_raster(view.rotation);
  if (view.continuous) scroll({view.page, view.page_offset}, 0);
  const auto key = spec.key(view.page);
  // Crossing a page during a drag must not reset its horizontal pan.
  if (current != key && !view.continuous) invalidate();
  current = key;
  std::array<resources::Demand, detail::image_slots> pages{};
  std::size_t n = 0;
  const auto add = [&](std::uint32_t page, resources::Priority priority) {
    if (n == 3) return;
    const auto id = spec.key(page);
    for (std::size_t i = 0; i < n; ++i)
      if (pages[i].key == id) return;
    pages[n++] = {id, priority, 0, spec.reservation()};
  };
  add(view.page, resources::Priority::visible);
  layers.clear();
  if (view.continuous) {
    detail::SlotBuffer storage;
    const detail::Flow anchor{view.page, view.page_offset};
    for (const auto& slot : detail::visible_slots(storage, anchor, view.pages, bounds, view.zoom)) {
      add(slot.page, resources::Priority::visible);
      layers.push_back({spec.key(slot.page), slot.bounds, slot.page});
    }
  }
  auto& strip = view.thumbnails;
  strip = {};
  if (thumb_count && thumb_first < view.pages) {
    strip.first = thumb_first;
    strip.count = std::min(thumb_count, view.pages - thumb_first);
    for (std::uint32_t i = 0; i < strip.count; ++i)
      pages[n++] = {preview.key(strip.first + i), resources::Priority::secondary, 0, preview.reservation()};
  } else if (view.search.phase != SearchPhase::searching && view.selection.phase != SelectionPhase::loading &&
      view.outline.phase != OutlinePhase::loading && view.links.phase != LinkPhase::checking) {
    if (view.page + 1 < view.pages) add(view.page + 1, resources::Priority::adjacent);
    if (view.page) add(view.page - 1, resources::Priority::adjacent);
  }
  images.update(cx, std::span(pages).first(n),
      [doc = document, spec, preview](resources::Key key, std::stop_token stop) {
        std::lock_guard lock(doc->lane);
        if (stop.stop_requested()) return resources::ImageResult(std::unexpected("Cancelled"));
        const auto& raster = key & detail::thumbnail_bit ? preview : spec;
        return raster.draw(*doc->provider, key, stop);
      });
}

void Reader::suspend(const WindowRuntimeContext& cx) {
  auto& s = *state_;
  if (s.owner != cx.window().runtime_id()) return;
  s.clear_search();
  clear_selection();
  clear_outline();
  s.set_owner(cx, {});
  s.bounds = {};
  s.view.thumbnails = {};
  if (s.view.opening) {
    s.cancel.request_stop();
    s.pending = true;
    s.view.opening = false;
  }
  s.images.update(cx, {}, {});
}

bool Reader::layout(Rect bounds, const WindowRuntimeContext& cx) {
  auto& s = *state_;
  s.set_owner(cx, cx.window().runtime_id());
  const auto [w, h] = bounds.size;
  const bool valid = w >= 32 && h >= 32 && w <= 65536 && h <= 65536 &&
      std::isfinite(bounds.origin.x + w) && std::isfinite(bounds.origin.y + h) &&
      bounds.origin.x + w > bounds.origin.x && bounds.origin.y + h > bounds.origin.y &&
      cx.scale.value > 0 && cx.scale.value <= 16;
  if (!valid || s.bounds.size.width != w || s.bounds.size.height != h ||
      s.bounds.origin.x != bounds.origin.x || s.bounds.origin.y != bounds.origin.y) {
    s.papers.count = 0;
    s.clear_link();
  }
  s.bounds = valid ? bounds : Rect{};
  if (!valid) clear_selection();
  if (!s.selection.dragging) s.release_selection(cx);
  if (s.drag && (!valid || !s.current)) {
    s.drag.reset();
    cx.release_pointer(s.element);
  }
  s.start(cx);
  if (valid && s.view.pages) {
    s.plan(cx);
    s.search_batch();
    s.select_batch();
    s.load_link();
    s.load_outline();
  } else {
    s.invalidate();
    s.view.thumbnails = {};
    s.images.update(cx, {}, {});
  }
  return valid;
}

} // namespace cgpui::pdf
