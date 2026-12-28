#pragma once

#include "grid_wpt_protocol.hpp"
#include "cgpui/ui/paint.hpp"

namespace grid_wpt {

// The overflow samples have no margin/border/padding on the word. Their
// resolved content clip is therefore the allocated physical item box.
struct WordClip {
  cgpui::PaintList& list;
  bool enabled;
  WordClip(cgpui::PaintList& out, const Box& b, std::optional<cgpui::Rect> box)
      : list(out), enabled(b.get("clip_word") != 0) {
    if (!enabled) return;
    for (auto side : {"top", "bottom", "left", "right"})
      for (auto edge : {"border_", "margin_", "padding_"})
        if (b.get(std::string(edge)+side)) throw std::runtime_error("unsupported decorated word clip");
    list.push_clip(box.value());
  }
  ~WordClip() { if (enabled) list.pop_clip(); }
};

} // namespace grid_wpt
