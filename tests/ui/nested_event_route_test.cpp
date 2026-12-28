#include "runtime_window_lifecycle_test_support.hpp"
#include "cgpui/ui/widget_tree.hpp"

#include <iostream>
#include <variant>

namespace rt = runtime_window_test;
using namespace cgpui;

namespace {

#define CHECK(expr) do { if (!(expr)) { \
  std::cerr << "window " << id.value << ", line " << __LINE__ << ": " #expr "\n"; \
  return false; \
} } while (false)

bool exercise(WindowRuntime& runtime, WindowRuntimeId id, rt::View& view, rt::NativeState& native) {
  const Window window(runtime, id);
  ViewId view_id{};
  ElementId leaf{};
  window.with_context([&](const ViewContext& cx) {
    view_id = cx.view_id;
    WidgetTreeBuilder tree(cx);
    tree.add(tree.root(), WidgetNode{.bounds = {{}, {80, 30}}, .focusable = true,
             .hit_testable = true}, true, &leaf);
    tree.install(cx);
  });
  CHECK(leaf.value != 0);

  std::optional<EventRoute> before, nested, restored;
  std::vector<EventDispatchRecord> finished;
  bool captured = false;
  bool deferred = false, early = false;
  bool matching_context = true;
  runtime.set_after_event_callback([&](const ViewContext& cx, const EventDispatchRecord& record) {
    const auto route = cx.current_event_route();
    matching_context &= cx.window_runtime_id == id && record.view_id == view_id &&
        route && route->event_kind == record.event_kind &&
        route->target_element_id == record.route.target_element_id &&
        route->target_view_id == view_id && record.route.target_view_id == view_id;
    finished.push_back(record);
  });
  view.on_event = [&](const PlatformEvent& event, const ViewContext& cx) {
    if (std::holds_alternative<PointerButton>(event)) {
      before = cx.current_event_route();
      cx.capture_pointer(leaf);
      captured = window.input_state().pointer_capture_owner == PointerCaptureOwner::element(leaf);
      cx.defer([&](const ViewContext&) { deferred = true; });
      native.emit(PointerCaptureChanged{.captured = false});
      early = deferred;
      // The original context is a snapshot. Read the live route after re-entry.
      cx.current_window().with_context([&](const ViewContext& fresh) {
        restored = fresh.current_event_route();
      });
      return EventResult::consumed_event();
    }
    if (std::holds_alternative<PointerCaptureChanged>(event)) {
      nested = cx.current_event_route();
    }
    return EventResult::unhandled();
  };
  native.emit(PointerButton{.button = MouseButton::left, .pressed = true, .position = {12, 13}});
  view.on_event = {};
  runtime.set_after_event_callback({});

  CHECK(before && before->event_kind == EventKind::pointer_button);
  CHECK(before->target_element_id == leaf && before->target_view_id == view_id);
  CHECK(captured && !window.input_state().pointer_capture_owner);
  CHECK(nested && nested->event_kind == EventKind::pointer_capture_changed);
  CHECK(nested->target_view_id == view_id && !nested->target_element_id);
  CHECK(matching_context && finished.size() == 2);
  const auto& inner = finished.front();
  const auto& outer = finished.back();
  CHECK(inner.sequence < outer.sequence);
  CHECK(inner.event_kind == EventKind::pointer_capture_changed && !inner.route.target_element_id);
  CHECK(inner.route.event_kind == inner.event_kind && !inner.result.consumed && !inner.result.cancelled);
  CHECK(outer.event_kind == EventKind::pointer_button && outer.route.target_element_id == leaf);
  CHECK(outer.route.event_kind == outer.event_kind && outer.result.consumed && !outer.result.cancelled);
  CHECK(restored && restored->event_kind == before->event_kind);
  CHECK(restored->target_element_id == leaf && restored->target_view_id == view_id);
  CHECK(restored->element_ancestry == before->element_ancestry);
  CHECK(restored->view_ancestry == before->view_ancestry);
  CHECK(deferred && !early);
  const auto* record = runtime.window_runtime_record(id);
  CHECK(record && record->last_event_dispatch && record->event_route);
  CHECK(record->last_event_dispatch->sequence == outer.sequence);
  CHECK(record->event_route->event_kind == outer.event_kind && record->event_route->target_element_id == leaf);
  return true;
}

bool cross_window(WindowRuntime& runtime, WindowRuntimeId id, rt::View& child, rt::Application& app) {
  const auto root = runtime.root_window_runtime_id();
  const auto native = app.children.back();
  using Row = std::pair<WindowRuntimeId, EventKind>;
  std::vector<Row> events;
  std::vector<WindowRuntimeId> actions;
  bool stable = true;
  runtime.set_after_event_callback([&](const ViewContext& cx, const EventDispatchRecord& record) {
    events.emplace_back(cx.window_runtime_id, record.event_kind);
    if (record.event_kind != EventKind::accessibility_action) return;
    const auto sequence = record.sequence;
    native->emit(WindowMoved{});
    stable = record.sequence == sequence && record.event_kind == EventKind::accessibility_action;
  });
  runtime.register_window_action("nested", [&](const ViewContext& cx) {
    actions.push_back(cx.window_runtime_id);
    if (cx.window_runtime_id == root) {
      native->emit(AccessibilityActionRequested{.element_id = 900});
      native->emit(NativeMenuCommand{.action_name = "nested"});
    }
    return EventResult::consumed_event();
  });
  child.on_event = [&](const PlatformEvent&, const ViewContext&) {
    app.root->emit(NativeMenuCommand{.action_name = "nested"});
    return EventResult::consumed_event();
  };
  native->emit(rt::key());
  child.on_event = {};
  runtime.set_after_event_callback({});
  runtime.register_window_action("nested", [](const ViewContext&) { return EventResult::unhandled(); });
  CHECK(stable);
  CHECK((actions == std::vector<WindowRuntimeId>{root, id}));
  CHECK((events == std::vector<Row>{{id, EventKind::accessibility_action}, {id, EventKind::window_moved},
         {id, EventKind::native_menu_command}, {root, EventKind::native_menu_command}, {id, EventKind::keyboard_key}}));
  const auto* main = runtime.window_runtime_record(root);
  CHECK(main && main->event_route && main->event_route->event_kind == EventKind::native_menu_command);
  child.on_event = [native](const PlatformEvent&, const ViewContext&) {
    native->emit(WindowCloseRequested{});
    return EventResult::unhandled();
  };
  native->emit(rt::key());
  const auto* closed = runtime.window_runtime_record(id);
  CHECK(closed && !closed->active && !closed->event_route && !closed->last_event_dispatch);
  return true;
}

} // namespace

int main() {
  rt::Application app;
  rt::View root;
  std::vector<std::unique_ptr<rt::Renderer>> renderers;
  WindowRuntime runtime(app, root, [&](const auto&) -> Result<Renderer*> {
    renderers.push_back(std::make_unique<rt::Renderer>(app.last_created));
    return renderers.back().get();
  });
  int failure = 2;
  app.on_run = [&] {
    const bool root_ok = exercise(runtime, runtime.root_window_runtime_id(), root, *app.root);
    auto view = std::make_unique<rt::View>();
    auto* child = view.get();
    const auto opened = runtime.try_open_window(WindowOptions{}.size(240, 120), std::move(view));
    if (!opened || app.children.empty()) return;
    const bool child_ok = exercise(runtime, opened->runtime_id, *child, *app.children.back());
    const bool cross_ok = cross_window(runtime, opened->runtime_id, *child, app);
    failure = root_ok && child_ok && cross_ok ? 0 : 1;
  };
  return runtime.run({}, {.request_initial_redraw = false}) == 0 ? failure : 3;
}
