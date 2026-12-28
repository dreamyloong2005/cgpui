// Simulated TestApp transport. Each child has a dynamic tree and its own IME sink.
#include "runtime_window_lifecycle_test_support.hpp"
#include "cgpui/ui/test_app.hpp"

#include <cmath>
#include <functional>
#include <iostream>
#include <memory>
#include <string>
#include <utility>

#define CHECK(...) do { if (!(__VA_ARGS__)) { std::cerr << __LINE__ << ": " #__VA_ARGS__ "\n"; return 1; } } while (false)

namespace {
using namespace cgpui;

struct Field {
  TextModel model;
  float width, pad;
  ElementId id{};
  WindowRuntime* runtime = nullptr;
  WindowRuntimeId window{};
  std::function<void(const ViewContext&)> probe;

  Field(std::string text, float w, float p) : model(std::move(text)), width(w), pad(p) {}

  std::unique_ptr<ElementTree> tree() {
    auto result = std::make_unique<ElementTree>();
    const auto style = Style{}.with_padding(edges(pad)).with_preferred_size({width, 70});
    id = result->set_root(text_input(model).style(style).font_size(20).build());
    return result;
  }

  TestAppWindow open(TestApp& app, float scale) {
    auto view = std::make_unique<runtime_window_test::View>();
    view->on_event = [this](const PlatformEvent& event, const ViewContext& cx) {
      if (probe && std::holds_alternative<KeyboardKey>(event)) probe(cx);
      return EventResult::unhandled();
    };
    view->on_render = [this](ViewContext& cx) {
      runtime = &cx.runtime;
      window = cx.window_runtime_id;
      cx.set_element_tree(tree()); // Same model and id, fresh element on every frame.
    };
    auto child = app.open_window(WindowOptions{}.size(200, 120), std::move(view));
    child.simulate_resize({200 * scale, 120 * scale}, {scale});
    child.draw_frame();
    return child;
  }

  Point point(float x, float y = 5) const { return {pad + x, pad + y}; }

  bool at(std::size_t anchor, std::size_t head, float x, float y = 0) const {
    const auto* record = runtime->window_runtime_record(window);
    if (!record || !record->active || !record->window || record->input.keyboard_focus_element_owner != id ||
        model.selection_anchor() != anchor || model.selection_head() != head || model.cursor() != head) return false;
    const auto ime = record->window->state().ime_text_input_placement;
    return ime && ime->byte_offset == head && ime->selection_anchor == anchor &&
        ime->surrounding_text == model.text() && ime->candidate_rect &&
        std::abs(ime->candidate_rect->origin.x - (pad + x)) < .01F &&
        std::abs(ime->candidate_rect->origin.y - (pad + y)) < .01F;
  }
};
} // namespace

int main() {
  set_default_text_shaping_backend(TextShapingBackend::deterministic_fallback);
  Field root("parent", 120, 3), bidi("ab\u05d0\u05d1cd", 100, 7), wrap("abcd", 20, 11);
  MemoryClipboard clipboard;
  TextModel other("abc");
  TestApp app;
  const auto a = bidi.open(app, 1.5F);
  const auto b = wrap.open(app, 2.F);
  CHECK(bidi.runtime && bidi.runtime == wrap.runtime);
  CHECK(bidi.window == a.runtime_id() && wrap.window == b.runtime_id() && bidi.window != wrap.window);

  // TestApp's parent is not either open_window() result. Give it a real focused
  // element and an explicit binding, deliberately colliding with both child ids.
  root.runtime = bidi.runtime;
  root.window = root.runtime->root_window_runtime_id();
  auto tree = root.tree();
  CHECK(root.window != bidi.window && root.window != wrap.window && root.id == bidi.id && root.id == wrap.id);
  (void)tree->layout_root({.constraints = {.max_size = {200, 120}}});
  root.model.set_selection(1, 4);
  root.runtime->set_element_tree(std::move(tree));
  root.runtime->bind_text_model(root.id, &root.model);
  root.runtime->request_keyboard_focus(root.id);
  CHECK(root.at(1, 4, 40));

  // Visual order a b Bet Alef c d: the x=20 seam has two distinct bytes.
  for (bool down : {true, false}) a.dispatch_pointer_button(MouseButton::left, down, bidi.point(18));
  CHECK(bidi.at(2, 2, 20) && !b.input_state().keyboard_focus_element_owner);
  a.dispatch_keystroke({.key_code = 39});
  CHECK(bidi.at(6, 6, 20));
  a.dispatch_keystroke({.key_code = 39});
  CHECK(bidi.at(4, 4, 30));
  a.dispatch_keystroke({.key_code = 39, .modifiers = {.shift = true}});
  CHECK(bidi.at(4, 2, 40) && bidi.model.selected_text() == "\u05d0");
  a.dispatch_keystroke({.key_code = 37, .modifiers = {.shift = true}});
  CHECK(bidi.at(4, 4, 30));
  a.dispatch_keystroke({.key_code = 37});
  CHECK(bidi.at(6, 6, 20) && root.at(1, 4, 40));

  for (bool down : {true, false}) b.dispatch_pointer_button(MouseButton::left, down, wrap.point(18));
  CHECK(wrap.at(2, 2, 20));
  b.dispatch_keystroke({.key_code = 39});
  b.draw_frame();
  CHECK(wrap.at(2, 2, 0, 20) && bidi.at(6, 6, 20));

  // Both windows own a drag. Only affinity changes on the second move in
  // each: the candidate must move even though the logical range is unchanged.
  a.dispatch_pointer_button(MouseButton::left, true, bidi.point(8));
  b.dispatch_pointer_button(MouseButton::left, true, wrap.point(2));
  a.dispatch_pointer_move(bidi.point(18));
  b.dispatch_pointer_move(wrap.point(18));
  CHECK(bidi.at(1, 2, 20) && wrap.at(0, 2, 20));
  a.dispatch_pointer_move(bidi.point(38));
  CHECK(bidi.at(1, 2, 40) && wrap.at(0, 2, 20));
  b.dispatch_pointer_move(wrap.point(2, 25));
  CHECK(wrap.at(0, 2, 0, 20) && root.at(1, 4, 40));
  b.dispatch_pointer_button(MouseButton::left, false, wrap.point(18));
  a.dispatch_pointer_move(bidi.point(150)); // Off the element, still in this window.
  CHECK(bidi.at(1, 8, 60) && wrap.at(0, 2, 20));
  a.dispatch_pointer_button(MouseButton::left, false, bidi.point(22));
  a.dispatch_pointer_move(bidi.point(8));
  a.draw_frame();
  CHECK(bidi.at(1, 6, 20) && wrap.at(0, 2, 20));
  CHECK(root.runtime->focused_text_model() == &root.model && root.at(1, 4, 40));
  CHECK(!root.model.can_undo() && !bidi.model.can_undo() && !wrap.model.can_undo());

  // Preedit replaces b + the RTL run on screen. Its start and candidate
  // positions differ; neither is the model cursor's display coordinate.
  const ImeComposition update{.text = "xy", .preedit_cursor_begin = 2, .preedit_cursor_end = 2};
  CHECK(a.dispatch_platform_event(update));
  CHECK(bidi.model.composition_text() == "xy" && bidi.at(1, 6, 30));
  const auto* record = bidi.runtime->window_runtime_record(bidi.window);
  const auto preedit = record->window->state().ime_text_input_placement;
  CHECK(preedit && std::abs(preedit->rect.origin.x - (bidi.pad + 10)) < .01F);
  a.dispatch_keystroke({.key_code = 37});
  CHECK(bidi.at(1, 6, 30) && bidi.model.has_composition());
  CHECK(a.dispatch_platform_event(ImeComposition{.phase = ImeCompositionPhase::cancel}));
  CHECK(!bidi.model.has_composition() && !bidi.model.can_undo() && bidi.at(1, 6, 20));
  CHECK(a.dispatch_platform_event(update));
  CHECK(a.dispatch_platform_event(ImeComposition{.phase = ImeCompositionPhase::commit, .text = "z"}));
  CHECK(!bidi.model.has_composition() && bidi.model.text() == "azcd" && bidi.at(2, 2, 20));
  CHECK(a.dispatch_platform_event(TextInput{.text = "K"}));
  CHECK(bidi.model.text() == "azKcd" && bidi.at(3, 3, 30));
  a.release_focus(bidi.id);
  CHECK(!a.input_state().keyboard_focus_element_owner && !record->window->state().ime_text_input_placement);
  CHECK(a.dispatch_platform_event(TextInput{.text = "!"}));
  CHECK(bidi.model.text() == "azKcd" && wrap.at(0, 2, 20) && root.at(1, 4, 40));
  CHECK(!root.model.can_undo() && !wrap.model.can_undo());
  // Context-bound commands must not silently target the same numbered
  // root field. Use a different model to force the logical-only path.
  root.runtime->set_clipboard(&clipboard);
  bool verified = false;
  wrap.probe = [&](const ViewContext& cx) {
    const auto rect = cx.focused_text_ime_rect();
    if (!rect || rect->element_id != wrap.id || rect->byte_offset != 2 ||
        !cx.test_context().copy_selection_to_clipboard() || clipboard.read_text() != "ab") return;
    cx.bind_text_model(wrap.id, &other);
    cx.bind_text_edit_action({.key_code = 'L', .edit_action = TextEditAction::move_previous});
    verified = !cx.focused_text_ime_rect();
  };
  b.dispatch_keystroke({.key_code = 'Q'});
  CHECK(verified && root.runtime->focused_text_model() == &root.model);
  wrap.probe = {};
  b.dispatch_keystroke({.key_code = 'L'});
  CHECK(other.cursor() == 2 && root.at(1, 4, 40));
  verified = false;
  wrap.probe = [&](const ViewContext& cx) {
    if (!cx.mutate_focused_text_model([](TextModel& m) { m.set_selection(0, 1); }) ||
        !cx.test_context().cut_selection_to_clipboard() || other.text() != "bc" ||
        !cx.test_context().paste_clipboard_text() || other.text() != "abc") return;
    cx.bind_text_model(wrap.id, nullptr);
    verified = true;
  };
  b.dispatch_keystroke({.key_code = 'Q'});
  CHECK(verified && wrap.at(0, 2, 20) && root.at(1, 4, 40));
  CHECK(root.model.text() == "parent" && !root.model.can_undo());
  return 0;
}
