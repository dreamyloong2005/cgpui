#include "reader_internal.hpp"
#include "cgpui/ui/paint.hpp"

#include <algorithm>

namespace cgpui::pdf {

void Reader::State::paint_flow(PaintList& list, const WorkbenchTheme& theme) {
  view.ready = false;
  view.page_bounds = {};
  const auto [w, h] = bounds.size;
  // The slot geometry never depends on worker completion. Fit each
  // image as in single-page mode and centre mixed aspects independently.
  const float overflow = w * std::max(0, view.zoom - 100) / 200;
  offset.x = std::clamp(offset.x, -overflow, overflow);
  offset.y = 0;
  for (const auto& [key, slot, number] : layers) {
    list.push_clip(slot);
    if (const auto image = images.find(key)) {
      const auto fit = std::min(w / image->pixel_width, h / image->pixel_height) * view.zoom / 100;
      const Size size{image->pixel_width * fit, image->pixel_height * fit};
      const auto pad = (w - size.width) / 2;
      const auto bound = std::max(0.0F, -pad);
      const auto x = slot.origin.x + pad + std::clamp(offset.x, -bound, bound);
      const auto y = slot.origin.y + (slot.size.height - size.height) / 2;
      const Rect page{{x, y}, size};
      list.draw_image(page, *image);
      paint_selection(list, number, page);
      if (key == current) {
        view.page_bounds = page;
        view.ready = true;
      }
    } else {
      const auto error = images.error(key);
      const auto y = std::max(slot.origin.y, bounds.origin.y);
      list.fill_text({{slot.origin.x, y}, {w, 26}}, theme.text,
                     error.empty() ? "Rendering page..." : error, theme.font, 14);
    }
    list.pop_clip();
  }
}

} // namespace cgpui::pdf
