#pragma once

#include "cgpui/pdf/reader.hpp"
#include "cgpui/ui/observation/frame.hpp"
#include "cgpui/ui/runtime_context.hpp"
#include "cgpui/ui/view.hpp"

#include <algorithm>
#include <iostream>
#include <string_view>

namespace lab::pdf::probe {

// Inspect the real Atlas annotation but never accept an external launch.
inline bool link_step(cgpui::pdf::Reader& reader, const cgpui::ViewContext& cx,
                      const cgpui::pdf::ReaderStatus& s, const cgpui::FrameSample& frame,
                      std::string_view phase, auto press, auto redraw) {
  using namespace cgpui;
  using cgpui::pdf::LinkPhase;
  constexpr std::string_view expected = "https://example.invalid/page/1";
  const auto find = [&](std::string_view name) { return std::ranges::find(frame.nodes, name, &NodeSample::name); };
  const auto end = frame.nodes.end(), page = find("PDF reader"), status = find("PDF link status");
  const auto url = find("PDF link URL"), open = find("Open link"), cancel = find("Cancel");
  const auto input = cx.test_context();
  if (s.page || s.pages != 300 || s.rotation || s.zoom != 100 || s.continuous || s.selection.enabled ||
      s.links.page || !s.links.error.empty() || frame.statistics.present_count != 1 ||
      page == end || !page->element_id || page->element_id != input.input_state().keyboard_focus_element_owner ||
      input.input_state().pointer_captured) return false;
  const bool hidden = url == end && open == end && reader.pending_link().empty();
  if (phase == "link-cancel") {
    if (s.links.phase != LinkPhase::idle || !hidden || status != end || cancel != end) return false;
    std::cout << "pdf.link input=injected page=1 url=" << expected << " prompt=ok esc=cleared" << std::endl;
    return reader.go_to(149) && redraw("race");
  }
  if (status == end || status->role != AccessibilityRole::label ||
      cancel == end || cancel->role != AccessibilityRole::button) return false;
  if (phase == "link-pick") {
    if (!hidden || s.links.phase != LinkPhase::idle || status->value != "Click a link on the page")
      return false;
    // PDF /Rect [68 106 278 126] uses a bottom-left origin. Pick its
    // vertical midpoint in top-left coordinates on the painted paper.
    const auto [origin, size] = s.page_bounds;
    const Point hit{origin.x + size.width * 140 / 612, origin.y + size.height * 676 / 792};
    if (!page->bounds || !contains(*page->bounds, hit)) return false;
    input.dispatch_pointer_button(MouseButton::left, true, hit);
    input.dispatch_pointer_button(MouseButton::left, false, hit);
    return redraw("link-wait");
  }
  if (phase != "link-wait") return false;
  if (s.links.phase == LinkPhase::checking) return hidden; // only the worker wakes the next frame
  return s.links.phase == LinkPhase::confirm && status->value == "Open external link?" &&
         reader.pending_link() == expected && url != end && url->role == AccessibilityRole::label &&
         url->value == expected && open != end && open->role == AccessibilityRole::button &&
         open->enabled && open->bounds && press(27, "link-cancel");
}

} // namespace lab::pdf::probe
