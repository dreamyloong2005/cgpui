#pragma once

#include "grid_wpt_style.hpp"
#include "cgpui/ui/element_slider_nodes.hpp"
#include "cgpui/ui/element_text_nodes.hpp"

namespace grid_wpt {

// The model must outlive the control that borrows it, including during
// grid intrinsic measurements. Keep both in the same native element.
struct InputStorage {
  cgpui::TextModel storage;
};

class EmptyInput final : private InputStorage, public cgpui::TextInputElement {
 public:
  explicit EmptyInput(cgpui::Style style) : TextInputElement(storage, std::move(style)) {}
};

inline cgpui::AnyElement empty_input(const Request& request, const Box& box) {
  const float em = box.get("text_em");
  if (request.kind != "geometry" || !(em > 0) || box.values.contains("text_char_0") ||
      box.values.contains("child_count") || box.values.contains("max_content"))
    throw std::runtime_error("expected empty text input");
  return std::make_unique<EmptyInput>(style_for(box).with_font_size(em));
}

inline cgpui::AnyElement range_input(const Request& r, const Box& box) {
  if (r.kind != "reftest" || r.property != "grid-panel" || r.boxes.size() != 2)
    throw std::runtime_error("expected a range input panel");
  auto style = style_for(box);
  // Both documents use the same native skin. Suppress the active
  // accent in the unthemed group; the thumb still covers the cross size.
  if (box.get("range_plain")) style.foreground_color = cgpui::rgb(120, 128, 140);
  return std::make_unique<cgpui::SliderElement>("range", cgpui::StyleState{.base=style}, 0, 100, 50, 1);
}

} // namespace grid_wpt
