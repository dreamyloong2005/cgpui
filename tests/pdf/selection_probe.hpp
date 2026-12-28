#pragma once

#include "flow_probe.hpp"
#include "cgpui/ui/runtime_context.hpp"
#include "cgpui/ui/view.hpp"

#include <iostream>

namespace lab::pdf::probe {

// In the atlas heading, only "Page 1" should change. Require changes
// inside both endpoints, not just a mark somewhere over the heading.
inline bool selection_pixels(const RendererFramePixels& before, Rect page,
                             const CaptureTicket& ticket, bool marked) {
  const auto now = ticket.pixels();
  const auto frame = ticket.frame();
  if (!now || !frame || !before.valid() || !now->valid() ||
      before.width != now->width || before.height != now->height ||
      before.encoding != now->encoding || frame->viewport.width <= 0 || frame->viewport.height <= 0)
    return false;
  unsigned changed = 0, control = 0, p = 0, one = 0;
  for (unsigned v = 48; v < 730; ++v) {
    for (unsigned u = 54; u < 558; ++u) {
      const auto x = (page.origin.x + page.size.width * u / 612) * now->width / frame->viewport.width;
      const auto y = (page.origin.y + page.size.height * v / 792) * now->height / frame->viewport.height;
      if (x < 0 || x >= now->width || y < 0 || y >= now->height) return false;
      const auto col = static_cast<unsigned>(x), row = static_cast<unsigned>(y);
      if (now->pixel_rgba8(col, row) == before.pixel_rgba8(col, row)) continue;
      if (v < 103 || v >= 143 || u < 178 || u >= 278) { ++control; continue; }
      ++changed;
      if (v >= 112 && v < 128) {
        if (u >= 186 && u < 197) ++p;
        if (u >= 266 && u < 272) ++one;
      }
    }
  }
  std::cout << "pdf.selection marked=" << marked << " changed_samples=" << changed
            << " control=" << control << " first=" << p << " last=" << one << std::endl;
  return !control && (marked ? changed > 800 && p && one : !changed);
}

inline bool selection_step(cgpui::pdf::Reader& reader, const ViewContext& cx,
                           const cgpui::pdf::ReaderStatus& s, const FrameSample& frame,
                           const CaptureTicket& ticket, const RendererFramePixels& before,
                           std::string_view phase, auto press, auto redraw, auto capture) {
  using enum cgpui::pdf::SelectionPhase;
  constexpr std::string_view expected = "Page 1";
  const auto& pick = s.selection;
  const auto node = std::ranges::find(frame.nodes, "PDF reader", &NodeSample::name);
  const auto input = cx.test_context();
  if (s.page || s.pages != 300 || s.rotation || s.zoom != 100 || s.continuous ||
      s.search.phase != cgpui::pdf::SearchPhase::idle || frame.statistics.present_count != 1 ||
      node == frame.nodes.end() || !node->element_id || input.input_state().pointer_captured ||
      node->element_id != input.input_state().keyboard_focus_element_owner || !pick.error.empty()) return false;
  if (phase == "select-open") return !pick.enabled && press('T', "select-drag");
  if (phase == "select-exit") return !pick.enabled && press('L', "link-pick");
  if (!pick.enabled) return false;
  if (phase.ends_with("-pixels") &&
      (ticket.status() != CaptureStatus::ready || !ticket.frame() || ticket.frame()->key != frame.key))
    return false;
  if (phase == "select-drag") {
    if (pick.phase != idle || !node->value.ends_with(", select text")) return false;
    // Reverse drag from the numeral to the P in Page, in PDF design units.
    const auto [origin, size] = s.page_bounds;
    const auto at = [&](float x) {
      return Point{origin.x + size.width * x / 612, origin.y + size.height * 120 / 792};
    };
    input.dispatch_pointer_button(MouseButton::left, true, at(269));
    const bool captured = input.input_state().pointer_captured;
    input.dispatch_pointer_move(at(191));
    input.dispatch_pointer_button(MouseButton::left, false, at(191));
    return captured && !input.input_state().pointer_captured && redraw("select-wait");
  }
  if (phase == "select-clear" || phase == "select-clear-pixels") {
    if (pick.phase != idle || pick.bytes || pick.rectangles || !reader.selected_text().empty()) return false;
    if (phase == "select-clear") return capture("select-clear-pixels");
    return selection_pixels(before, s.page_bounds, ticket, false) && press('T', "select-exit");
  }
  if (phase == "select-wait" && pick.phase == loading) return true; // rely on worker wakeup
  if (pick.phase != ready || pick.first_page || pick.last_page || !pick.rectangles ||
      pick.bytes != expected.size() || reader.selected_text() != expected ||
      !node->value.ends_with(", 6 bytes selected")) return false;
  if (phase == "select-wait") return capture("select-pixels");
  return phase == "select-pixels" && selection_pixels(before, s.page_bounds, ticket, true) &&
         press(27, "select-clear");
}

} // namespace lab::pdf::probe
