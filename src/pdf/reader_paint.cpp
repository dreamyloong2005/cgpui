#include "reader_internal.hpp"
#include "cgpui/ui/paint.hpp"

#include <algorithm>

namespace cgpui::pdf {

Rect Reader::State::position(const ImageAssetDescriptor& image) {
  const auto [w, h] = bounds.size;
  const float scale = std::min(w / image.pixel_width, h / image.pixel_height) * view.zoom / 100;
  const Size size{image.pixel_width * scale, image.pixel_height * scale};
  const auto x = (w - size.width) / 2, y = (h - size.height) / 2;
  const float dx = std::max(0.0F, -x), dy = std::max(0.0F, -y);
  offset.x = std::clamp(offset.x, -dx, dx);
  offset.y = std::clamp(offset.y, -dy, dy);
  return {{bounds.origin.x + x + offset.x, bounds.origin.y + y + offset.y}, size};
}

void Reader::paint(PaintList& list, const WorkbenchTheme& theme) {
  auto& s = *state_;
  s.papers.count = 0;
  s.images.flush(list);
  if (!s.bounds.size.width) return;
  list.push_clip(s.bounds);
  s.reveal_hit();
  if (s.view.continuous && !s.layers.empty()) {
    s.paint_flow(list, theme);
  } else if (const auto image = s.images.find(s.current)) {
    s.view.page_bounds = s.position(*image);
    list.draw_image(s.view.page_bounds, *image);
    s.paint_selection(list, s.view.page, s.view.page_bounds);
    s.view.ready = true;
  } else {
    s.view.ready = false;
    const auto error = status().error;
    const auto message = !error.empty() ? error : s.view.opening ? "Opening document..." :
                         s.view.pages ? "Rendering page..." : "No document";
    list.fill_text({s.bounds.origin, {s.bounds.size.width, 26}}, theme.text, message, theme.font, 14);
  }
  if (s.view.ready) s.paint_hit(list);
  list.pop_clip();
}

void Reader::append_elements(WidgetTreeBuilder& builder, WidgetTreeBuilder::NodeHandle parent, bool focus) {
  auto& s = *state_;
  if (!s.bounds.size.width) return;
  if (builder.focused_element() != s.element) s.selection.preedit = false;
  const auto v = status();
  auto value = v.error;
  if (value.empty() && v.pages)
    value = "Page " + std::to_string(v.page + 1) + " of " + std::to_string(v.pages) +
            ", " + std::to_string(v.zoom) + "%, " + std::to_string(v.rotation) + " degrees";
  if (v.pages && v.continuous) value += ", continuous";
  if (value.empty()) value = v.opening ? "Opening document" : "No document";
  if (v.selection.enabled) {
    value += ", Left/Right move, Shift extend, Ctrl/Cmd+A select page, Ctrl/Cmd+C copy, Esc clear";
    if (v.selection.phase == SelectionPhase::ready) {
      const auto& head = s.selection.result.head;
      value += ", pages " + std::to_string(v.selection.first_page + 1) + "-" +
               std::to_string(v.selection.last_page + 1) + ", end page " + std::to_string(s.selection.head.page + 1);
      if (head.count) value += ", box " + std::to_string(head.index + 1) + " of " + std::to_string(head.count);
    }
    value += ", select text";
    switch (v.selection.phase) {
      case SelectionPhase::loading: value += ", selecting"; break;
      case SelectionPhase::ready: value += ", " + std::to_string(v.selection.bytes) + " bytes selected"; break;
      case SelectionPhase::no_text: value += ", no text layer"; break;
      case SelectionPhase::error: value += ", " + v.selection.error; break;
      default: break;
    }
  }
  builder.add(parent, WidgetNode{.name = "PDF reader", .value = value,
      .bounds = s.bounds, .focusable = true, .hit_testable = true,
      .cursor = v.selection.enabled ? CursorShape::text : CursorShape::default_arrow}, true, &s.element);
  if (focus) builder.request_focus(&s.element);
}

} // namespace cgpui::pdf
