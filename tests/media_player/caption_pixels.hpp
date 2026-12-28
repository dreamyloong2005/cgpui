#pragma once

#include "cgpui/ui/observation/observer.hpp"

#include <algorithm>
#include <array>
#include <iostream>

namespace lab::media::probe {

// The fixture has no white features in the caption strip. Inspect both
// lines independently, including the same paused frame with CC disabled.
inline bool caption_pixels(const cgpui::CaptureTicket& ticket, cgpui::Rect strip,
                           std::string_view expected, bool hidden, bool fullscreen = false) {
  const auto image = ticket.pixels();
  const auto frame = ticket.frame();
  if (!image || !image->valid() || !frame || frame->viewport.width <= 0 ||
      frame->viewport.height <= 0 || strip.size.width <= 0) return false;
  const auto node = [&](std::string_view name) {
    return std::ranges::find(frame->nodes, name, &cgpui::NodeSample::name);
  };
  const auto cue = node("Subtitle");
  const bool has_cc = node(hidden ? "Show subtitles" : "Hide subtitles") != frame->nodes.end();
  if (has_cc == fullscreen ||
      (cue == frame->nodes.end()) != expected.empty() ||
      (!expected.empty() && cue->value != expected)) return false;
  const auto sx = image->width / frame->viewport.width, sy = image->height / frame->viewport.height;
  const auto [x, y] = strip.origin;
  std::array<unsigned, 2> white{};
  for (unsigned row = 0; row < 2; ++row) {
    const auto top = y + row * 32;
    for (auto j = static_cast<unsigned>(top * sy); j < (top + 30) * sy; ++j)
      for (auto i = static_cast<unsigned>(x * sx); i < (x + strip.size.width) * sx; ++i) {
        const auto pixel = image->pixel_rgba8(i, j);
        if (!pixel) return false;
        if ((*pixel)[0] > 210 && (*pixel)[1] > 210 && (*pixel)[2] > 210) ++white[row];
      }
  }
  std::cout << "cue_bytes=" << expected.size() << " cc=" << !hidden
            << " bright=" << white[0] << ',' << white[1] << '\n';
  const auto matches = [](unsigned count, bool text) { return text ? count >= 25 : count == 0; };
  return matches(white[0], expected.contains('\n')) && matches(white[1], !expected.empty());
}

} // namespace lab::media::probe
