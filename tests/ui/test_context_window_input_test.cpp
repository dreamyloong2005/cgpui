#include "runtime_window_lifecycle_test_support.hpp"
#include "cgpui/ui/widget_tree.hpp"

#include <iostream>
#include <variant>

namespace rt = runtime_window_test;
using namespace cgpui;

#define CHECK(x) do { if (!(x)) { std::cerr << __LINE__ << ": " #x "\n"; failure = 1; return; } } while (false)

int main() {
  rt::Application app;
  rt::View root;
  std::vector<std::unique_ptr<rt::Renderer>> renderers;
  ElementId child_id{};
  const ElementId root_id{901};
  std::vector<EventKind> events;
  int routed_keys = 0;
  bool correct_window = true;
  int failure = 2;
  WindowRuntime runtime(app, root, [&](const auto&) -> Result<Renderer*> {
    renderers.push_back(std::make_unique<rt::Renderer>(app.last_created));
    return renderers.back().get();
  });
  app.on_run = [&] {
    auto view = std::make_unique<rt::View>();
    view->on_render = [&](ViewContext& cx) {
      WidgetTreeBuilder tree(cx);
      tree.add(tree.root(), WidgetNode{.bounds = {{}, {80, 30}}, .focusable = true,
               .hit_testable = true}, true, &child_id);
      tree.install(cx);
    };
    view->on_event = [&](const PlatformEvent& event, const ViewContext& cx) {
      const auto test = cx.test_context();
      const auto route = test.current_event_route();
      if (std::holds_alternative<KeyboardKey>(event) && route &&
          route->target_element_id == child_id &&
          test.input_state().keyboard_focus_element_owner == child_id)
        ++routed_keys;
      return EventResult::unhandled();
    };
    const auto opened = runtime.try_open_window(WindowOptions{}.size(240, 120), std::move(view));
    CHECK(opened && !app.children.empty());
    const auto native = app.children.back();
    native->emit(WindowRedrawRequested{});
    CHECK(child_id.value != 0 && child_id != root_id);
    const Window child(runtime, opened->runtime_id);
    const auto* main_window = runtime.window_runtime_record(runtime.root_window_runtime_id());
    CHECK(main_window && main_window->window && main_window->renderer);
    // Legacy aggregate contexts omit the origin and should still target the root.
    const WindowRuntimeContext manual{
        .runtime = runtime, .application = app, .platform_window = *main_window->window,
        .renderer = *main_window->renderer, .view_id = main_window->root_view_id};
    CHECK(manual.test_context().runtime_id() == runtime.root_window_runtime_id());
    manual.test_context().focus(root_id);
    CHECK(runtime.input_state().keyboard_focus_element_owner == root_id);
    runtime.set_after_event_callback([&, id = opened->runtime_id, view_id = opened->root_view_id](
        const ViewContext& cx, const EventDispatchRecord& record) {
      correct_window &= cx.window_runtime_id == id && record.view_id == view_id;
      events.push_back(record.event_kind);
    });
    child.with_context([&](const ViewContext& cx) {
      const auto test = cx.test_context();
      CHECK(test.runtime_id() == child.runtime_id());
      CHECK(!test.input_state().keyboard_focus_element_owner);
      test.focus(child_id);
      CHECK(child.input_state().keyboard_focus_element_owner == child_id);
      CHECK(test.input_state().keyboard_focus_element_owner == child_id);
      CHECK(runtime.input_state().keyboard_focus_element_owner == root_id);
      test.dispatch_keystroke(rt::key());
      CHECK(test.simulate_keystrokes("ctrl-j ctrl-k"));
      CHECK(routed_keys == 3);
      test.release_focus(child_id);
      CHECK(!child.input_state().keyboard_focus_element_owner);
      CHECK(!test.input_state().keyboard_focus_element_owner);
      test.dispatch_window_activation(true);
      test.dispatch_window_focus(true);
      CHECK(test.input_state().focused && child.input_state().focused);
      test.dispatch_pointer_move({12, 13});
      test.dispatch_pointer_button(MouseButton::left, true, {12, 13});
      test.dispatch_pointer_button(MouseButton::left, false, {12, 13});
      test.dispatch_pointer_scroll({0, 2}, {12, 13});
      CHECK(test.input_state().pointer_position.x == 12);
      CHECK(child.input_state().pointer_position.y == 13);
      const std::vector<EventKind> expected{
          EventKind::keyboard_key, EventKind::keyboard_key, EventKind::keyboard_key,
          EventKind::window_activated, EventKind::window_focused, EventKind::pointer_moved,
          EventKind::pointer_button, EventKind::pointer_button, EventKind::pointer_scrolled};
      CHECK(correct_window && events == expected);
      CHECK(runtime.input_state().pointer_position.x == 0);
      CHECK(runtime.input_state().keyboard_focus_element_owner == root_id);

      // A child can close during a callback. Its remaining input must not hit the root.
      native->emit(WindowCloseRequested{});
      CHECK(!child.active());
      events.clear();
      test.release_focus(root_id);
      CHECK(runtime.input_state().keyboard_focus_element_owner == root_id);
      test.focus(child_id);
      test.dispatch_keystroke(rt::key());
      test.dispatch_pointer_move({31, 42});
      test.dispatch_window_focus(false);
      CHECK(events.empty() && !test.input_state().keyboard_focus_element_owner);
      CHECK(runtime.input_state().keyboard_focus_element_owner == root_id);
      failure = 0;
    });
  };
  return runtime.run({}, {.request_initial_redraw = false}) == 0 ? failure : 3;
}
