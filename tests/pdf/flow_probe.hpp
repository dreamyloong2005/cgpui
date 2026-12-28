#pragma once

#include "cgpui/pdf/reader.hpp"
#include "cgpui/ui/observation/capture.hpp"

#include <algorithm>
#include <cmath>
#include <string>
#include <string_view>

namespace lab::pdf::probe {
using namespace cgpui;

enum class Ink { blue, red, violet, teal };

// The fixture's header and peak bar are flat patches in PDF design units.
// The lower half of pages 298 and 299 has its peak in column six.
inline bool sample(const CaptureTicket& ticket, Rect page, Ink ink, bool peak = false) {
  const auto image = ticket.pixels();
  const auto frame = ticket.frame();
  if (!image || !frame || !image->valid() || frame->viewport.width <= 0 || frame->viewport.height <= 0)
    return false;
  const auto x = page.origin.x + page.size.width * (peak ? 342 : 70) / 612;
  const auto y = page.origin.y + page.size.height * (peak ? 500 : 60) / 792;
  if (!contains({{}, frame->viewport}, {x, y})) return false;
  const auto pixel = image->pixel_rgba8(static_cast<unsigned>(x * image->width / frame->viewport.width),
                                        static_cast<unsigned>(y * image->height / frame->viewport.height));
  if (!pixel) return false;
  const auto [r, g, b, a] = *pixel;
  if (!a) return false;
  switch (ink) {
    case Ink::blue: return b > r + 65 && b > g + 25;
    case Ink::red: return r > g + 55 && r > b + 55;
    case Ink::violet: return b > r + 40 && r > g + 8;
    case Ink::teal: return g > r + 50 && b > r + 45 && g + 12 > b && b + 35 > g;
  }
  return false;
}

// Called after the anchor page is ready. Other visible pages can take more
// frames (one upload per frame); only the reader's wakeups drive that wait.
inline bool flow_step(cgpui::pdf::Reader& reader, const cgpui::pdf::ReaderStatus& s,
                      const FrameSample& frame, const CaptureTicket& ticket, std::string_view phase,
                      auto press, auto redraw, auto capture) {
  const auto node = std::ranges::find(frame.nodes, "PDF reader", &NodeSample::name);
  if (node == frame.nodes.end() || !node->bounds || s.pages != 300 || s.rotation) return false;
  const auto& viewport = *node->bounds;
  const bool continuous = phase != "flow-single" && phase != "flow-fit" && phase != "flow-home";
  const auto value = "Page " + std::to_string(s.page + 1) + " of 300, " + std::to_string(s.zoom) +
                     "%, 0 degrees" + (continuous ? ", continuous" : "");
  if (s.continuous != continuous || node->value != value) return false;

  const bool two = phase == "flow-half" || phase == "flow-pair-pixels";
  const bool three = phase == "flow-triple" || phase == "flow-triple-pixels";
  if (phase.ends_with("-pixels") &&
      (ticket.status() != CaptureStatus::ready || !ticket.frame() || ticket.frame()->key != frame.key ||
       frame.statistics.present_count != 1)) return false;
  const std::size_t visible = two ? 2 : three ? 3 : 1;
  const auto zoom = three || phase == "flow-single" ? 50 : 100;
  const auto page = phase == "flow-open" || phase == "flow-home" ? 0u :
                    two || phase == "flow-end" ? 299u : 298u;
  const double stride = static_cast<double>(viewport.size.height) * zoom / 100 + 12;
  const auto center = viewport.origin.y + viewport.size.height / 2 - s.page_offset * stride;
  const auto actual = s.page_bounds.origin.y + s.page_bounds.size.height / 2;
  if (s.page != page || s.zoom != zoom || s.page_offset != (two ? -0.5 : 0) ||
      std::abs(center - actual) > 1 || s.images.visible != visible || s.images.ready > visible)
    return false;
  if (s.images.ready < visible) return true;
  if (phase == "flow-open") return press(35, "flow-end");
  if (phase == "flow-end") return reader.scroll_by(-stride / 2) && redraw("flow-half");
  if (phase == "flow-half") return capture("flow-pair-pixels");
  if (phase == "flow-triple") return capture("flow-triple-pixels");

  // All pages in the synthetic document have identical dimensions. Sample
  // different page colors in the same readback, not just the cache counters.
  auto previous = s.page_bounds, next = s.page_bounds;
  previous.origin.y -= static_cast<float>(stride);
  next.origin.y += static_cast<float>(stride);
  if (phase == "flow-pair-pixels")
    return sample(ticket, previous, Ink::violet, true) && sample(ticket, s.page_bounds, Ink::red) &&
           reader.go_to(298) && reader.zoom_by(-2) && redraw("flow-triple");
  if (phase == "flow-triple-pixels")
    return sample(ticket, previous, Ink::teal, true) && sample(ticket, s.page_bounds, Ink::violet) &&
           sample(ticket, next, Ink::red) && press('C', "flow-single");
  if (phase == "flow-single") return press('0', "flow-fit");
  if (phase == "flow-fit") return press(36, "flow-home");
  return phase == "flow-home" && press(114, "find-open");
}

} // namespace lab::pdf::probe
