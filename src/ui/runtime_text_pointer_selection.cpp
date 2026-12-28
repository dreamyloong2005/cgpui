#include "ui_internal.hpp"
#include "observation/dispatch_internal.hpp"

namespace cgpui {

bool WindowRuntime::apply_text_pointer_selection(
    const PlatformEvent& event, const EventRoute& route, WindowRuntimeRecord* record) {
  const auto* button = std::get_if<PointerButton>(&event);
  const auto* moved = std::get_if<PointerMoved>(&event);
  const auto* capture = std::get_if<PointerCaptureChanged>(&event);
  const auto* focus = std::get_if<WindowFocused>(&event);
  const bool cancel = (capture && !capture->captured) || (focus && !focus->focused);
  if (!cancel && !moved && (!button || button->button != MouseButton::left)) return false;

  const auto window = record ? record->runtime_id : root_window_runtime_id();
  auto& drag = record ? state_->elements.window_element_hosts_.at(window.value).text_drag
                      : state_->input.text_pointer_selection_drag_;
  if (cancel) {
    drag.reset();
    return false;
  }
  const bool press = button && button->pressed;
  if (press) drag.reset();
  else if (!drag) return false;
  const auto id = press ? route.target_element_id : std::optional{drag->element_id};
  if (!id) return false;
  const auto trace_selection = [&] {
    if (auto* trace = state_->diagnostics.dispatch_)
      trace->append({DispatchStage::text_selection, *id, {}, {}, EventResult::consumed_event()});
  };
  auto* input = record ? element_tree_for_record(*record)->find_as<TextInputElement>(*id)
                       : routed_text_input(*id);
  TextModel* model = input && input->enabled() ? input->model() : nullptr;
  if (!model || model->has_composition() || (drag && drag->model != model)) {
    drag.reset();
    if (!press && button) trace_selection();
    return !press && button;
  }

  const auto hit = text_offset_for_point(*input, button ? button->position : moved->position,
                                         record ? record->scale : state_->windows.scale_);
  if (press && hit) {
    const auto kind = text_selection_granularity_for_click_count(button->click_count);
    if (kind == TextSelectionGranularity::caret) {
      model->set_selection(hit->byte_offset, hit->byte_offset, hit->affinity);
      drag = TextPointerSelectionDrag{*id, hit->byte_offset, model};
    } else {
      const auto range = kind == TextSelectionGranularity::word
          ? model->word_selection_range_at(hit->byte_offset)
          : model->line_selection_range_at(hit->byte_offset);
      model->set_selection(range.start, range.end);
    }
  } else if (!press) {
    if (hit) model->set_selection(drag->anchor_offset, hit->byte_offset, hit->affinity);
    if (button) drag.reset();
  }
  if (!press) trace_selection();
  if (hit) request_paint_for_window(window);
  return !press;
}

std::optional<TextHitTestResult> WindowRuntime::text_offset_for_point(
    const TextElement& element, Point point, DpiScale scale) const {
  const auto bounds = element.text_bounds();
  if (!bounds) return {};
  const auto measurement = measure_text(element.text(), element.font(), element.font_size(), scale);
  return hit_test_text_position(measurement, *bounds, point);
}

} // namespace cgpui
