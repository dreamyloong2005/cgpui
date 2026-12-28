#pragma once

#include "../../examples/pdf/scene.hpp"
#include "flow_probe.hpp"
#include "cgpui/ui/runtime_context.hpp"

#include <iostream>
#include <utility>

namespace lab::pdf::probe {

// Compare the *page*, not the field or status text, to its unmarked
// first frame. A matching heading must change while the plot stays put.
inline bool heading(const RendererFramePixels& before, Rect page, const CaptureTicket& ticket, bool marked) {
  const auto now = ticket.pixels();
  const auto frame = ticket.frame();
  if (!now || !frame || !now->valid() || before.width != now->width || before.height != now->height ||
      before.encoding != now->encoding) return false;
  unsigned changed = 0, control = 0;
  for (unsigned v = 48; v < 730; ++v) {
    for (unsigned u = 54; u < 558; ++u) {
      const auto x = (page.origin.x + page.size.width * u / 612) * now->width / frame->viewport.width;
      const auto y = (page.origin.y + page.size.height * v / 792) * now->height / frame->viewport.height;
      if (x < 0 || x >= now->width || y < 0 || y >= now->height) return false;
      const auto at = (static_cast<std::size_t>(y) * now->width + static_cast<unsigned>(x)) * 4;
      if (std::equal(now->rgba8.data() + at, now->rgba8.data() + at + 4, before.rgba8.data() + at)) continue;
      if (v >= 99 && v < 145 && u >= 68 && u < 274) ++changed;
      else ++control;
    }
  }
  std::cout << "pdf.highlight marked=" << marked << " changed_samples=" << changed
            << " control=" << control << std::endl;
  return !control && (marked ? changed > 2000 : !changed);
}

// Read both the field/status semantics and the rendered page. Never poll
// for progress by scheduling another frame while a batch is outstanding.
inline bool search_step(Scene& scene, const ViewContext& cx, const cgpui::pdf::ReaderStatus& s,
                        const FrameSample& frame, const CaptureTicket& ticket,
                        const RendererFramePixels& before, std::string_view phase, auto redraw, auto capture) {
  using enum cgpui::pdf::SearchPhase;
  const auto& result = s.search;
  const auto field = std::ranges::find(frame.nodes, "PDF find", &NodeSample::name);
  const auto status = std::ranges::find(frame.nodes, "PDF search status", &NodeSample::name);
  if (s.continuous || s.pages != 300 || frame.statistics.present_count != 1) return false;
  const auto input = cx.test_context();
  if (phase == "find-close" || phase == "find-clear-pixels") {
    const auto page = std::ranges::find(frame.nodes, "PDF reader", &NodeSample::name);
    if (field != frame.nodes.end() || status != frame.nodes.end() || page == frame.nodes.end() ||
        !page->element_id || input.input_state().keyboard_focus_element_owner != page->element_id ||
        result.phase != idle || s.page || result.rectangles) return false;
    if (phase == "find-close") return capture("find-clear-pixels");
    return ticket.status() == CaptureStatus::ready && ticket.frame() && ticket.frame()->key == frame.key &&
           heading(before, s.page_bounds, ticket, false) && redraw("select-open");
  }
  if (field == frame.nodes.end() || status == frame.nodes.end() ||
      field->role != AccessibilityRole::text_input || !field->element_id ||
      field->element_id != input.input_state().keyboard_focus_element_owner) return false;
  const auto key = [&](unsigned code, std::string_view next, bool shift = false) {
    input.dispatch_keystroke({.key_code = code, .modifiers = {.shift = shift}});
    return redraw(next);
  };
  const auto enter = [&](std::string text, std::string_view next) {
    return scene.handle_event(TextInput{.text = std::move(text)}, cx).consumed && redraw(next);
  };
  if (phase == "find-open")
    return field->value.empty() && !s.page && enter("CGPUI Page 300", "find-typed");
  const bool first = phase == "find-typed" || phase == "find-last" || phase == "find-last-pixels";
  if (field->value != (first ? "CGPUI Page 300" : "CGPUI Page")) return false;
  if (phase == "find-typed") return result.phase == idle && key(13, "find-last");
  if (phase == "find-short") return result.phase == idle && key(114, "find-back", true);
  if (result.phase == searching)
    return result.scanned < 300 && status->value == "Searching " + std::to_string(result.scanned) + " / 300";
  if (result.phase != match || result.page != s.page || !result.byte_offset || !result.rectangles ||
      status->value != "Page " + std::to_string(s.page + 1) + "  ·  Byte " + std::to_string(result.byte_offset))
    return false;
  if (phase.ends_with("-pixels") &&
      (ticket.status() != CaptureStatus::ready || !ticket.frame() || ticket.frame()->key != frame.key))
    return false;
  if (phase == "find-last") return s.page == 299 && result.scanned == 300 && capture("find-last-pixels");
  if (phase == "find-last-pixels") {
    if (!sample(ticket, s.page_bounds, Ink::red)) return false;
    input.dispatch_keystroke({.key_code = 'A', .modifiers = {.control = true}});
    return enter("CGPUI Page", "find-short");
  }
  if (phase == "find-back") return s.page == 299 && result.scanned == 1 && key(114, "find-prev", true);
  if (phase == "find-prev") return s.page == 298 && result.scanned == 2 && capture("find-prev-pixels");
  if (phase == "find-prev-pixels") return sample(ticket, s.page_bounds, Ink::violet) && key(114, "find-next");
  if (phase == "find-next") return s.page == 299 && result.scanned == 2 && key(114, "find-wrap");
  if (phase == "find-wrap") return !s.page && result.scanned == 2 && capture("find-wrap-pixels");
  return phase == "find-wrap-pixels" && sample(ticket, s.page_bounds, Ink::blue) &&
         heading(before, s.page_bounds, ticket, true) && key(27, "find-close");
}

} // namespace lab::pdf::probe
