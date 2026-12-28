// Real root-window routing; simulated platform events and IME transport.
#include "runtime_frame_readiness_test_support.hpp"

#include <cmath>
#include <iostream>
#include <memory>
#include <string>
#include <utility>

#define CHECK(...) do { if (!(__VA_ARGS__)) { std::cerr << __LINE__ << ": " #__VA_ARGS__ "\n"; return false; } } while (false)

namespace {
using namespace cgpui;
using Action = TextEditAction;
constexpr float pad = 7;
constexpr auto mixed = "ab\u05d0\u05d1cd";

struct Field {
  TextModel model;
  readiness_test::Fixture f;
  ElementId id;
  TextInputElement* input;

  Field(std::string text, float width, bool bind = true) : model(std::move(text)) {
    auto tree = std::make_unique<ElementTree>();
    const auto style = Style{}.with_padding(edges(pad)).with_preferred_size({width, 80});
    id = tree->set_root(text_input(model).style(style).font_size(20).build());
    input = tree->find_as<TextInputElement>(id);
    f.runtime.set_element_tree(std::move(tree)); // No manually bound model.
    if (!bind) return;
    for (bool shift : {false, true}) {
      f.runtime.bind_text_edit_action({.key_code = 37, .modifiers = {.shift = shift},
          .edit_action = shift ? Action::extend_previous : Action::move_previous});
      f.runtime.bind_text_edit_action({.key_code = 39, .modifiers = {.shift = shift},
          .edit_action = shift ? Action::extend_next : Action::move_next});
    }
    f.runtime.bind_text_edit_action({.key_code = 'Z', .modifiers = {.control = true}, .edit_action = Action::undo});
    f.runtime.bind_text_edit_action({.key_code = 'Y', .modifiers = {.control = true}, .edit_action = Action::redo});
  }

  void emit(const PlatformEvent& event) { f.app.emit(f.app.root, event); }
  void key(unsigned code, bool shift = false) {
    emit(KeyboardKey{.key_code = code, .modifiers = {.shift = shift}});
  }
  void click(float x, float y = 5) {
    for (bool down : {true, false})
      emit(PointerButton{.button = MouseButton::left, .pressed = down, .position = {pad + x, pad + y}});
  }
  bool run(bool (*script)(Field&), float scale) {
    bool passed = false;
    const int status = f.run([&] {
      emit(WindowResized{.size = {640, 480}, .scale = {scale}});
      f.paint(f.app.root);
      passed = input && script(*this);
    });
    return status == 0 && passed && !f.errors;
  }

  bool at(std::size_t anchor, std::size_t head, float x, float y = 0, std::size_t preedit = 0) {
    CHECK(f.runtime.focused_text_model() == &model);
    CHECK(model.selection_anchor() == anchor && model.selection_head() == head && model.cursor() == head);
    const auto here = [&](Rect r) {
      return std::abs(r.origin.x - (pad + x)) < .01F && std::abs(r.origin.y - (pad + y)) < .01F;
    };
    const auto candidate = f.runtime.focused_text_ime_rect();
    CHECK(candidate && candidate->element_id == id && candidate->byte_offset == head && here(candidate->rect));
    f.paint(f.app.root); // A layout pass must not lose the selected side of a seam.
    const auto window = f.app.root->native->state();
    const auto& ime = window.ime_text_input_placement;
    CHECK(ime && ime->candidate_rect && here(*ime->candidate_rect) && ime->byte_offset == head);
    CHECK(ime->selection_anchor == anchor && ime->surrounding_text == model.text());
    PaintList list;
    list.set_scale(window.scale);
    input->paint(list);
    int carets = 0, selections = 0;
    for (const auto& command : list.commands()) {
      if (command.kind == PaintCommandKind::text_selection) ++selections;
      if (command.kind != PaintCommandKind::text_caret) continue;
      CHECK(command.text_caret.byte_offset == head + preedit && here(command.text_caret.rect));
      ++carets;
    }
    return carets == 1 && (selections != 0) == (anchor != head);
  }
};

bool directions(Field& t) {
  // Deterministic visual columns: a b Bet Alef c d. Do not use the visual
  // movement, hit testing or caret geometry helpers to compute the oracle.
  constexpr std::size_t byte[]{0, 1, 2, 6, 4, 2, 6, 7, 8};
  constexpr float x[]{0, 10, 20, 20, 30, 40, 40, 50, 60};
  for (int i : {2, 5, 3, 6}) {
    t.click(x[i] + (byte[i] == 2 ? -2 : 2));
    CHECK(t.at(byte[i], byte[i], x[i]));
  }
  t.click(2);
  CHECK(t.at(0, 0, 0));
  for (bool extend : {false, true}) {
    for (int i = 1; i <= 8; ++i) {
      t.key(39, extend);
      CHECK(t.at(extend ? 0 : byte[i], byte[i], x[i]));
    }
    for (int i = 7; i >= 0; --i) {
      t.key(37, extend);
      CHECK(t.at(extend ? 0 : byte[i], byte[i], x[i]));
    }
  }
  // Two different source stops at the same x select the entire RTL run.
  for (unsigned collapse : {37U, 39U}) {
    t.click(18);
    t.key(39, true);
    CHECK(t.at(2, 6, 20) && t.model.selected_text() == "\u05d0\u05d1");
    t.key(collapse);
    CHECK(collapse == 37 ? t.at(6, 6, 20) : t.at(2, 2, 40));
  }
  t.click(42);
  t.key(37, true);
  CHECK(t.at(6, 2, 40) && !t.model.can_undo() && t.model.edit_history_status().revision == 0);
  t.emit(TextInput{.text = "X"});
  CHECK(t.model.text() == "abXcd" && t.at(3, 3, 30));
  t.emit(KeyboardKey{.key_code = 'Z', .modifiers = {.control = true}});
  CHECK(t.model.text() == mixed && !t.model.can_undo() && t.at(6, 2, 40));
  t.key(37);
  CHECK(t.at(6, 6, 20) && t.model.can_redo());
  t.emit(KeyboardKey{.key_code = 'Y', .modifiers = {.control = true}});
  CHECK(t.model.text() == "abXcd" && t.at(3, 3, 30));

  t.click(8);
  t.emit(ImeComposition{.text = "xy", .preedit_cursor_begin = 1, .preedit_cursor_end = 1});
  for (unsigned code : {37U, 39U}) for (bool shift : {false, true}) {
    t.key(code, shift);
    CHECK(t.model.composition_text() == "xy" && t.at(1, 1, 20, 0, 1));
  }
  t.emit(ImeComposition{.phase = ImeCompositionPhase::cancel});
  return !t.model.has_composition() && t.model.text() == "abXcd" && t.at(1, 1, 10);
}

bool wrapped(Field& t) {
  t.click(18);
  CHECK(t.at(2, 2, 20));
  t.key(39);
  CHECK(t.at(2, 2, 0, 20));
  t.key(39);
  CHECK(t.at(3, 3, 10, 20));
  t.click(2, 25);
  CHECK(t.at(2, 2, 0, 20));
  t.key(37);
  CHECK(t.at(2, 2, 20));
  t.key(37);
  CHECK(t.at(1, 1, 10));
  t.key(39, true);
  CHECK(t.at(1, 2, 20));
  t.key(39, true);
  CHECK(t.at(1, 2, 0, 20));
  t.key(37, true);
  CHECK(t.at(1, 2, 20) && !t.model.can_undo());
  // The two-argument form resets the chosen side to the upper line.
  t.model.set_selection(2, 2);
  t.key(39);
  CHECK(t.at(2, 2, 0, 20));
  t.key(39, true);
  CHECK(t.at(2, 3, 10, 20));
  t.key(37);
  return t.at(2, 2, 0, 20);
}

bool breaks(Field& t) {
  t.click(8);
  CHECK(t.at(1, 1, 10));
  t.key(39);
  CHECK(t.at(3, 3, 0, 20));
  t.key(39);
  CHECK(t.at(4, 4, 0, 40));
  t.key(37);
  t.key(37);
  CHECK(t.at(1, 1, 10));
  t.key(39, true);
  CHECK(t.model.selected_text() == "\r\n");
  t.key(39);
  CHECK(t.at(3, 3, 0, 20));
  t.key(37, true);
  CHECK(t.model.selected_text() == "\r\n");
  t.key(37);
  return t.at(1, 1, 10) && !t.model.can_undo();
}

bool defaults(Field& t) {
  t.click(18);
  t.key(39, true);
  CHECK(t.at(2, 6, 20));
  t.key(39);
  CHECK(t.at(2, 2, 40));
  t.key(37);
  return t.at(4, 4, 30) && !t.model.can_undo();
}
} // namespace

int main() {
  set_default_text_shaping_backend(TextShapingBackend::deterministic_fallback);
  for (float scale : {1.F, 1.5F, 2.F}) {
    if (!Field(mixed, 160).run(directions, scale)) return 1;
    if (!Field("abcd", 20).run(wrapped, scale)) return 2;
    if (!Field("a\r\n\nb", 160, false).run(breaks, scale)) return 5;
    if (!Field(mixed, 160, false).run(defaults, scale) || !Field("abcd", 20, false).run(wrapped, scale)) return 4;
  }
  // No routed input: the standalone model still navigates logically.
  TextModel model(mixed);
  model.set_selection(2, 2);
  return model.apply_edit_action(Action::move_next) && model.cursor() == 4 ? 0 : 3;
}
