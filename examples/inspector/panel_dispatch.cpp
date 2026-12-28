#include "panel_dispatch.hpp"
#include "timeline.hpp"

namespace inspector {
using namespace cgpui;
namespace {
using std::to_string;

const char* event_label(EventKind kind) {
  switch (kind) {
    case EventKind::accessibility_action: return "Accessibility";
    case EventKind::window_activated: return "Activation";
    case EventKind::window_focused: return "Window focus";
    case EventKind::window_minimized: return "Minimize";
    case EventKind::window_restored: return "Restore";
    case EventKind::window_resized: return "Resize";
    case EventKind::window_moved: return "Move window";
    case EventKind::window_close_requested: return "Close request";
    case EventKind::pointer_moved: return "Pointer move";
    case EventKind::pointer_exited: return "Pointer exit";
    case EventKind::pointer_button: return "Pointer button";
    case EventKind::pointer_scrolled: return "Scroll";
    case EventKind::pointer_capture_changed: return "Pointer capture";
    case EventKind::drag_entered: return "Drag enter";
    case EventKind::drag_updated: return "Drag update";
    case EventKind::drag_dropped: return "Drop";
    case EventKind::drag_exited: return "Drag exit";
    case EventKind::native_menu_command: return "Menu command";
    case EventKind::keyboard_key: return "Key";
    case EventKind::text_input: return "Text input";
    case EventKind::ime_composition: return "IME composition";
    case EventKind::ime_delete_surrounding_text: return "IME delete";
    default: return "Other event";
  }
}

const char* stage_label(DispatchStage stage) {
  switch (stage) {
    case DispatchStage::target: return "Target";
    case DispatchStage::bubble: return "Bubble";
    case DispatchStage::click_target: return "Click target";
    case DispatchStage::click_bubble: return "Click bubble";
    case DispatchStage::view: return "View";
    case DispatchStage::action: return "Action handler";
    case DispatchStage::accessibility: return "Accessibility";
    case DispatchStage::scroll: return "Scroll";
    case DispatchStage::text_selection: return "Text selection";
  }
  return "Unknown stage";
}

std::string owner(const DispatchStep& step) {
  if (step.action == ActionScope::app) return "Application";
  if (step.action == ActionScope::window) return "Window";
  if (step.element)
    return (step.action == ActionScope::focused_element ? "Focused element #" : "Element #") +
           to_string(step.element->value);
  if (step.view) return "View #" + to_string(step.view->value);
  return "Owner unavailable";
}

const char* outcome(bool consumed, bool cancelled) {
  if (cancelled) return consumed ? "Consumed, cancelled" : "Cancelled";
  return consumed ? "Consumed" : "Not consumed";
}

std::string wall(std::optional<std::uint64_t> ns) {
  if (!ns) return "N/A";
  if (*ns < 1000) return to_string(*ns) + " ns";
  const auto scale = *ns < 1'000'000 ? 1000 : *ns < 1'000'000'000 ? 1'000'000 : 1'000'000'000;
  const auto fraction = to_string(1000 + (*ns % scale) / (scale / 1000)).substr(1);
  const char* unit = scale == 1000 ? " us" : scale == 1'000'000 ? " ms" : " s";
  return to_string(*ns / scale) + "." + fraction + unit;
}
} // namespace

const char* invalidation_label(DispatchInvalidation kind) {
  switch (kind) {
    case DispatchInvalidation::none: return "none";
    case DispatchInvalidation::paint: return "paint";
    case DispatchInvalidation::layout: return "layout";
    case DispatchInvalidation::render: return "render";
  }
  return "N/A";
}

DispatchLines dispatch_lines(const Dispatch& event) {
  const auto target = event.target ? "#" + to_string(event.target->value) : "none";
  const auto count = event.steps ? to_string(*event.steps) : "N/A";
  return {event_label(event.kind), "Target " + target + "   View #" + to_string(event.view) +
              "   Request: " + (event.steps ? invalidation_label(event.invalidation) : "N/A"),
          "Returns: " + count + (event.truncated ? " (truncated)" : "") +
              (event.history_clipped ? " (older rows lost)" : "") +
              "   " + outcome(event.consumed, event.cancelled) + "   Depth: " + to_string(event.depth)};
}

DispatchLines dispatch_lines(const HandlerReturn& handler) {
  const auto& result = handler.step.result;
  return {stage_label(handler.step.stage), owner(handler.step) + "    Wall (incl.): " + wall(handler.step.elapsed_ns),
          "Event #" + to_string(handler.dispatch_sequence) + "   Return " + to_string(handler.ordinal) +
              "   " + outcome(result.consumed, result.cancelled) + "   Request: " +
              invalidation_label(handler.step.invalidation)};
}

} // namespace inspector
