#pragma once

#include "window_runtime_test_support.hpp"

#include <stdexcept>

namespace flex_routes {
using namespace cgpui;

inline AnyElement button_node(const char* name, int order, int& clicks) {
  Style style;
  style.preferred_size = {20, 15};
  auto button = std::make_unique<ButtonElement>(name, StyleState{.base=style},
      [&](const ElementEventContext&) {
        ++clicks;
        return EventResult::unhandled();
      });
  button->set_flex_item({.order=order});
  return button;
}

inline RuntimeFixture* fixture;
inline ElementId action;

inline void input_sequence() {
  auto& send = fixture->window.callback;
  for (auto code : {9u, 13u, 9u, 32u, 9u})
    send(KeyboardKey{.key_code=code, .action=KeyAction::pressed});
  send(KeyboardKey{.key_code=9, .action=KeyAction::pressed, .modifiers={.shift=true}});
  for (bool down : {true, false})
    send(PointerButton{.button=MouseButton::left, .pressed=down, .position={5, 5}});
  send(AccessibilityActionRequested{.kind=AccessibilityActionKind::invoke, .element_id=action.value});
}

inline void runtime_test(bool wrapped) {
  RuntimeFixture app;
  fixture = &app;
  app.app.on_run = &input_sequence;
  int a = 0, b = 0, c = 0, skipped = 0;
  auto root = std::make_unique<FlexElement>(FlexStyle{});
  auto& row = *root;
  auto button = button_node("A", 1, a);
  const auto& one = *button;
  if (wrapped) {
    auto box = std::make_unique<StyledElement>(Style{}, std::move(button));
    box->set_flex_item({.order=1});
    row.append_child(std::move(box));
  } else row.append_child(std::move(button));
  row.append_child(button_node("B", -2, b));
  auto disabled = button_node("Disabled", 0, skipped);
  disabled->set_enabled(false);
  row.append_child(std::move(disabled));
  auto negative = button_node("Not tabbed", 0, skipped);
  negative->set_focus_metadata({.tab_index=-1});
  row.append_child(std::move(negative));
  auto positive = button_node("Priority", 2, c);
  positive->set_focus_metadata({.tab_index=2});
  row.append_child(std::move(positive));
  auto tree = std::make_unique<ElementTree>();
  AnyElement owner = std::move(root);
  if (wrapped) owner = std::make_unique<StyledElement>(Style{}, std::move(owner));
  const auto root_id = tree->set_root(std::move(owner));
  (void)tree->layout_root({});
  auto first = one.id(), second = row.children()[1]->id(), priority = row.children()[4]->id();
  if (wrapped && (!first.value || tree->parent(first) != row.children()[0]->id() ||
                  tree->parent(row.id()) != root_id))
    throw std::runtime_error("inner buttons must route through ordinary blocks and the Flex parent");
  action = first;
  WindowRuntime runtime(app.app, app.view, [&](const RenderSurfaceDescriptor&) {
    return Result<Renderer*>{&app.renderer};
  });
  runtime.set_element_tree(std::move(tree));
  std::vector<ElementId> focus;
  runtime.set_after_event_callback([&](const WindowRuntimeContext& context, const EventDispatchRecord& record) {
    if (record.event_kind == EventKind::keyboard_key)
      focus.push_back(context.input.keyboard_focus_element_owner.value_or(ElementId{}));
  });
  const auto code = runtime.run(WindowDescriptor{}, WindowRuntimeOptions{.request_initial_redraw=true});
  fixture = nullptr;
  if (code || !first.value || second == root_id || first == second ||
      focus != std::vector{priority, priority, first, first, second, first})
    throw std::runtime_error("Tab and Shift+Tab must use source order after positive tab indices");
  if (a != 2 || b != 1 || c != 1 || skipped != 0)
    throw std::runtime_error("keyboard activation, hit testing and AX Invoke must each fire exactly once");
}

} // namespace flex_routes
