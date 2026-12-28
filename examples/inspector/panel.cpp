#include "panel.hpp"

#include "cgpui/prelude.hpp"

#include <algorithm>

namespace inspector {
using namespace cgpui;

Panel::Panel(Session& session) : session_(session) {}

std::optional<NodeHandle> Panel::selected() const { return selected_; }

AnyElement Panel::render(ViewContext& cx) {
  if (session_.timeline.active()) return {};
  const auto frame = session_.ticket.frame();
  const auto generation = cx.renderer.backend_info().device_generation;
  if (frame != frame_) {
    frame_ = frame;
    image_.reset();
    preview_ = {};
    if (frame_) {
      const auto pixels = session_.ticket.pixels();
      image_ = devtools::preview_image({1}, frame_->viewport, *pixels);
      auto area = layout::canvas;
      if (!session_.live_path.empty()) {
        area.origin.y += 20;
        area.size.height -= 20;
      }
      preview_ = devtools::fit_preview(area, frame_->viewport, *pixels);
      upload_ = true;
    }
    filter();
  }
  if (generation != device_) upload_ = true;
  device_ = generation;
  live_ = frame_ && frame_ == session_.observer->latest(frame_->key.window);
  return {};
}

EventResult Panel::handle_event(const PlatformEvent& event, const ViewContext& cx) {
  if (session_.controls_locked) return EventResult::unhandled();
  auto& trace = session_.timeline;
  const auto* pressed = std::get_if<KeyboardKey>(&event);
  if (!trace.active() && session_.editing_enabled && (session_.editing || (pressed && pressed->key_code == 115)))
    return edit_event(event, cx);
  if (pressed && pressed->action == KeyAction::pressed && pressed->key_code == 118) {
    session_.trace_control(trace.active() ? TraceControl::close : TraceControl::open);
    cx.request_render();
    return EventResult::consumed_event();
  }
  if (trace.active()) {
    if (!pressed || pressed->action != KeyAction::pressed) return EventResult::unhandled();
    switch (pressed->key_code) {
      case 27: session_.trace_control(TraceControl::close); break;
      case 32: session_.trace_control(TraceControl::pause); break;
      case 36: session_.trace_control(TraceControl::home); break;
      case 38: session_.trace_control(TraceControl::newer); break;
      case 40: session_.trace_control(TraceControl::older); break;
      case 119: trace.toggle_cpu(); break; // F8: change the view, not the recording.
      case 120: trace.toggle_cpu(CpuView::ui); break; // F9
      default: return EventResult::unhandled();
    }
    cx.request_render();
    return EventResult::consumed_event();
  }
  if (const auto* button = std::get_if<PointerButton>(&event);
      button && button->pressed && button->button == MouseButton::left) {
    click(button->position, cx.runtime);
  } else if (pressed && pressed->action == KeyAction::pressed) {
    switch (pressed->key_code) {
      case 116: session_.capture(cx.runtime, false); break; // F5
      case 117: // F6: after a gap click, enter the first slot instead of skipping it.
        if (flex_focus_ == FlexFocus::slot) ++command_;
        else flex_focus_ = FlexFocus::slot;
        break;
      case 9: session_.capture(cx.runtime, true); break;
      case 38: select_parent(); break;
      case 8:
        if (!query_.empty()) query_.pop_back();
        filter();
        break;
      case 27: query_.clear(); filter(); break;
      case 13:
      case 40:
        reset_command();
        if (!rows_.empty()) {
          auto iter = selected_ ? std::ranges::find(rows_, *selected_) : rows_.end();
          selected_ = iter == rows_.end() || ++iter == rows_.end() ? rows_.front() : *iter;
          method_ = "Tree";
        }
        break;
      default: return EventResult::unhandled();
    }
  } else if (const auto* text = std::get_if<TextInput>(&event)) {
    const auto size = query_.size();
    for (char c : text->text) if (c >= 32 && c < 127 && query_.size() < 28) query_ += c;
    if (query_.size() == size) return EventResult::unhandled();
    filter();
  } else return EventResult::unhandled();
  cx.request_render();
  return EventResult::consumed_event();
}

} // namespace inspector
