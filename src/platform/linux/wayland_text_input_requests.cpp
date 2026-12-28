#include "wayland_text_input_internal.hpp"
#include "wayland_surrounding_internal.hpp"

namespace cgpui {

void WaylandTextInput::apply_placement(WaylandWindow& window) {
  const auto& placement = wayland_window_state(window).ime_text_input_placement;
  WaylandSurrounding context;
  if (placement.has_value()) {
    context = wayland_surrounding(
        placement->surrounding_text, placement->byte_offset, placement->selection_anchor);
    wayland_window_text_input_surrounding_text(
        window, context.text, context.cursor, context.anchor);
    wayland_window_text_input_content_type(
        window,
        placement->content_hint,
        placement->content_purpose);
  }
  if (text_input_ == nullptr) {
    return;
  }

  if (placement.has_value()) {
    const Rect& rect = placement->candidate_rect.has_value()
        ? *placement->candidate_rect
        : placement->rect;
    zwp_text_input_v3_enable(text_input_);
    zwp_text_input_v3_set_surrounding_text(
        text_input_, context.text.c_str(), context.cursor, context.anchor);
    zwp_text_input_v3_set_content_type(
        text_input_,
        placement->content_hint,
        placement->content_purpose);
    zwp_text_input_v3_set_cursor_rectangle(
        text_input_,
        static_cast<std::int32_t>(rect.origin.x),
        static_cast<std::int32_t>(rect.origin.y),
        static_cast<std::int32_t>(rect.size.width),
        static_cast<std::int32_t>(rect.size.height));
  } else {
    zwp_text_input_v3_disable(text_input_);
  }
  zwp_text_input_v3_commit(text_input_);
  if (display_ != nullptr) {
    (void)wl_display_flush(display_);
  }
}

} // namespace cgpui
