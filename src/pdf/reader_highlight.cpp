#include "reader_internal.hpp"
#include "cgpui/ui/paint.hpp"

#include <algorithm>

namespace cgpui::pdf {
namespace {

// The provider has already handled the page's built-in rotation.
Rect turn(Rect box, int degrees) {
  const auto [x, y] = box.origin;
  const auto [w, h] = box.size;
  switch (degrees) {
    case 90: return {{1 - y - h, x}, {h, w}};
    case 180: return {{1 - x - w, 1 - y - h}, {w, h}};
    case 270: return {{y, 1 - x - w}, {h, w}};
    default: return box;
  }
}

float centre(float fraction, float length, float viewport) {
  const auto range = std::max(0.0F, (length - viewport) / 2);
  return std::clamp((0.5F - fraction) * length, -range, range);
}

void paint_marks(PaintList& list, Rect page, int rotation, std::span<const Rect> boxes, Color ink) {
  const auto [origin, size] = page;
  list.push_clip(page);
  for (const auto& box : boxes) {
    const auto [p, extent] = turn(box, rotation);
    const Rect rect{{origin.x + p.x * size.width, origin.y + p.y * size.height},
                    {extent.width * size.width, extent.height * size.height}};
    list.fill_rect(rect, ink);
  }
  list.pop_clip();
}

} // namespace

void Reader::State::reveal_hit() {
  const bool selecting = selection.reveal && selection.head.page == view.page;
  if (!current || (!selecting && (highlights.empty() || view.search.page != view.page))) return;
  const auto image = images.find(current);
  if (!image) return;
  const auto [w, h] = bounds.size;
  const auto fit = std::min(w / image->pixel_width, h / image->pixel_height) * view.zoom / 100;
  const auto [p, size] = turn(selecting ? selection.result.head.ink : highlights.front(), view.rotation);
  selection.reveal = false;
  offset = {centre(p.x + size.width / 2, fit * image->pixel_width, w),
            centre(p.y + size.height / 2, fit * image->pixel_height, h)};
  if (!view.continuous) return;

  // A matched page starts centred. At zoom <= 100 it already fits;
  // above 100, moving only within its excess height keeps this same
  // page as the sole visible slot. No new raster or frame is required.
  view.page_offset = -offset.y / detail::stride(h, view.zoom);
  if (view.zoom > 100) {
    for (auto& layer : layers)
      if (layer.key == current)
        layer.slot.origin.y = bounds.origin.y + (h - layer.slot.size.height) / 2 + offset.y;
  }
}

void Reader::State::paint_hit(PaintList& list) {
  if (highlights.empty() || !current || view.search.page != view.page) return;
  paint_marks(list, view.page_bounds, view.rotation, highlights, {1.0F, 0.72F, 0.05F, 0.48F});
}

void Reader::State::paint_selection(PaintList& list, std::uint32_t page, Rect area) {
  if (papers.count < papers.drawn.size()) papers.drawn[papers.count++] = {page, area};
  if (view.selection.phase != SelectionPhase::ready) return;
  for (const auto& item : selection.result.pages) {
    if (item.page != page) continue;
    paint_marks(list, area, view.rotation, item.boxes, {0.17F, 0.57F, 1.0F, 0.46F});
    break;
  }
}

} // namespace cgpui::pdf
