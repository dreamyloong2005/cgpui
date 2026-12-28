#include "runtime_window_lifecycle_test_support.hpp"
#include "cgpui/ui/keyed_widget_tree.hpp"
#include "cgpui/ui/text_model.hpp"

#include <iostream>
#include <string_view>

namespace {
namespace rt = runtime_window_test;
using namespace cgpui;

#define CHECK(x) do { if (!(x)) { std::cerr << __LINE__ << ": " #x "\n"; return 1; } } while (false)

bool dragging(const ViewInputState& state, ElementId id) {
  return state.keyboard_focus_element_owner == id && state.hovered_element_id == id &&
         state.active_element_id == id && state.pointer_down_element_id == id &&
         state.dragging && state.dragging_element_id == id && state.pointer_captured &&
         state.pointer_capture_owner == PointerCaptureOwner::element(id) &&
         state.cursor_shape == CursorShape::pointing_hand;
}

bool retired(const ViewInputState& state) {
  return !state.keyboard_focus_element_owner && !state.hovered_element_id &&
         !state.active_element_id && !state.pointer_down_element_id &&
         !state.dragging && !state.dragging_element_id && !state.clicked_element_id &&
         !state.pointer_captured && !state.pointer_capture_owner &&
         state.cursor_shape == CursorShape::default_arrow;
}

struct Probe {
  KeyedWidgetTree tree;
  TextModel model{"42"};
  int invocations = 0;
  int sequences = 0;
};

int exercise(const ViewContext& cx, rt::NativeState& native, Probe& probe) {
  auto& runtime = cx.runtime;
  const auto test = cx.test_context();
  const Window root = cx.current_window();
  CHECK(root.runtime_id() == runtime.root_window_runtime_id());
  auto& tree = probe.tree;
  auto& model = probe.model;
  ElementId leaf, container;
  auto control = [&](std::string_view key, AccessibilityRole role, std::size_t parent = 0) {
    return KeyedWidget{.key = key, .parent = parent, .node = {
        .role = role, .bounds = {{65, 48}, {38, 20}}, .focusable = true, .hit_testable = true,
        .cursor = CursorShape::pointing_hand,
        .on_action = [&probe](const AccessibilityActionRequested&) {
          ++probe.invocations;
          return EventResult::consumed_event();
        }}, .id_out = &leaf};
  };
  KeyedWidget first[]{control("field", AccessibilityRole::text_input), {.key = "obsolete"}};
  CHECK(tree.install(cx, first) && leaf.value);
  const auto original = leaf;
  const auto root_id = runtime.element_tree()->root_id();
  CHECK(runtime.emplace_element_state<int>(original, 17));
  CHECK(runtime.emplace_element_state<int>(root_id, 21));
  test.dispatch_pointer_move({70, 52});
  test.dispatch_pointer_button(MouseButton::left, true, {70, 52});
  cx.focus(original);
  cx.capture_pointer(original);
  test.dispatch_pointer_move({75, 55});
  CHECK(dragging(runtime.input_state(), original));
  runtime.bind_text_model(original, &model);
  native.emit(ImeComposition{.text = "9"});
  CHECK(model.has_composition());

  const auto* installed = runtime.element_tree();
  ElementId untouched{700};
  KeyedWidget duplicate[]{control("field", AccessibilityRole::button),
                          {.key = "field", .parent = 1, .id_out = &untouched}};
  KeyedWidget missing[]{{.key = "", .id_out = &untouched}};
  KeyedWidget forward[]{{.key = "a", .parent = 2, .id_out = &untouched}, {.key = "b"}};
  CHECK(!tree.install(cx, duplicate) && !tree.install(cx, missing) && !tree.install(cx, forward));
  CHECK(duplicate[0].node.on_action && leaf == original);
  KeyedWidgetTree stranger;
  CHECK(!stranger.install(cx, {}));
  CHECK(runtime.element_tree() == installed && untouched.value == 700);
  CHECK(dragging(runtime.input_state(), original) && model.has_composition());

  // Reorder, reparent and retire a sibling without disturbing the surviving field.
  KeyedWidget nested[]{
      {.key = "panel", .node = {.bounds = {{50, 40}, {80, 40}}}, .id_out = &container},
      control("field", AccessibilityRole::text_input, 1)};
  CHECK(tree.install(cx, nested) && leaf == original && container != leaf);
  CHECK(runtime.element_tree()->parent(leaf) == container);
  CHECK(runtime.element_tree()->hit_test_root({70, 52}) == leaf);
  CHECK(runtime.element_tree()->root_id() == root_id);
  CHECK(runtime.element_state<int>(root_id) && *runtime.element_state<int>(root_id) == 21);
  CHECK(runtime.element_state<int>(leaf) && *runtime.element_state<int>(leaf) == 17);
  CHECK(runtime.focused_text_model() == &model && model.composition_text() == "9");
  CHECK(dragging(runtime.input_state(), original) && dragging(root.input_state(), original));

  cx.register_action("save", [&probe](const ViewContext&) {
    ++probe.sequences;
    return EventResult::consumed_event();
  });
  CHECK(cx.bind_key("ctrl-k ctrl-s", "save"));
  const KeyboardKey prefix{.key_code = 'K', .modifiers = {.control = true}};
  const KeyboardKey suffix{.key_code = 'S', .modifiers = {.control = true}};
  test.dispatch_keystroke(prefix);
  KeyedWidget changed[]{control("field", AccessibilityRole::button)};
  CHECK(tree.install(cx, changed) && leaf.value && leaf != original && leaf != container);
  CHECK(retired(runtime.input_state()) && retired(root.input_state()));
  CHECK(!model.has_composition() && model.text() == "42");
  CHECK(!runtime.element_tree()->get(original) && !runtime.element_state<int>(leaf));
  test.dispatch_pointer_button(MouseButton::left, false, {70, 52});
  CHECK(!runtime.input_state().clicked_element_id);
  cx.focus(leaf);
  test.dispatch_keystroke(suffix);
  CHECK(!probe.sequences);
  test.dispatch_keystroke(prefix);
  test.dispatch_keystroke(suffix);
  CHECK(probe.sequences == 1);
  cx.focus(original);
  CHECK(!runtime.focused_text_model()); // The retired binding itself is gone, not just focus.
  cx.blur(original);
  auto invoke = [&](ElementId id) {
    native.emit(AccessibilityActionRequested{.kind = AccessibilityActionKind::invoke,
                                             .element_id = id.value});
  };
  invoke(original);
  CHECK(!probe.invocations);
  invoke(leaf);
  CHECK(probe.invocations == 1);

  test.dispatch_pointer_button(MouseButton::left, true, {70, 52});
  test.dispatch_pointer_button(MouseButton::left, false, {70, 52});
  CHECK(runtime.input_state().clicked_element_id == leaf);
  const auto button = leaf;
  KeyedWidget renamed[]{control("other", AccessibilityRole::button)};
  CHECK(tree.install(cx, renamed) && leaf != button && retired(runtime.input_state()));
  const auto other = leaf;
  tree.forget("other"); // Removed then restored before a new frame was drawn.
  KeyedWidget restored[]{control("other", AccessibilityRole::button)};
  CHECK(tree.install(cx, restored) && leaf != other && leaf != button);
  const auto fresh = leaf;
  cx.focus(fresh);
  CHECK(tree.install(cx, {}) && !runtime.input_state().keyboard_focus_element_owner);
  KeyedWidget again[]{control("other", AccessibilityRole::button)};
  CHECK(tree.install(cx, again) && leaf != fresh && leaf != other && leaf != button);
  invoke(fresh);
  CHECK(probe.invocations == 1);
  // The second key borrows storage from the first node, moved before it.
  const auto current = leaf;
  KeyedWidget borrowed[]{{.key = "panel", .node = {.name = "other"}},
                         control("temporary", AccessibilityRole::button)};
  borrowed[1].key = borrowed[0].node.name;
  CHECK(tree.install(cx, borrowed) && leaf == current);
  CHECK(runtime.element_tree()->get(leaf)->key()->value == "other");
  // Early retirement must not erase another (temporarily disabled)
  // element's binding. The same key may be enabled again on the next frame.
  ElementId kept;
  KeyedWidget pending[]{control("other", AccessibilityRole::button),
      {.key = "kept", .node = {.role = AccessibilityRole::text_input, .focusable = true,
                               .enabled = false}, .id_out = &kept}};
  CHECK(tree.install(cx, pending));
  runtime.bind_text_model(kept, &model);
  cx.focus(leaf);
  tree.forget("other");
  tree.retire_forgotten_leaves(cx);
  CHECK(!runtime.input_state().keyboard_focus_element_owner);
  invoke(leaf);
  CHECK(probe.invocations == 1);
  KeyedWidget enabled[]{{.key = "kept", .node = {.role = AccessibilityRole::text_input,
                                                .focusable = true}}};
  CHECK(tree.install(cx, enabled));
  cx.focus(kept);
  CHECK(runtime.focused_text_model() == &model);
  return 0;
}
} // namespace

int main() {
  rt::Application app;
  rt::View view;
  Probe probe;
  std::unique_ptr<rt::Renderer> renderer;
  WindowRuntime runtime(app, view, [&](const auto&) -> Result<Renderer*> {
    renderer = std::make_unique<rt::Renderer>(app.last_created);
    return renderer.get();
  });
  int result = 2;
  app.on_run = [&] {
    Window(runtime, runtime.root_window_runtime_id()).with_context(
        [&](const ViewContext& cx) { result = exercise(cx, *app.root, probe); });
  };
  return runtime.run({}, {.request_initial_redraw = false}) == 0 ? result : 3;
}
