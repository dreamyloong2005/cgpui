// Root-window routing with simulated input. In RTL visual arrows oppose logical edits.
#include "runtime_frame_readiness_test_support.hpp"

#include <iostream>
#include <memory>
#include <utility>

#define CHECK(...) do { if (!(__VA_ARGS__)) { std::cerr << __LINE__ << ": " #__VA_ARGS__ "\n"; return false; } } while (false)

namespace {
using namespace cgpui;
constexpr auto rtl = "\u05d0\u05d1\u05d2";

struct Probe {
  TextModel field{rtl}, other{rtl};
  readiness_test::Fixture f;
  int single = 0, sequence = 0;

  void key(unsigned code, KeyboardModifiers modifiers = {}) {
    f.app.emit(f.app.root, KeyboardKey{.key_code = code, .modifiers = modifiers});
  }

  bool exercise() {
    auto& runtime = f.runtime;
    auto tree = std::make_unique<ElementTree>();
    const auto id = tree->set_root(text_input(field).font_size(20).build());
    const auto* input = tree->find_as<TextInputElement>(id);
    runtime.set_element_tree(std::move(tree));
    runtime.request_keyboard_focus(id);
    CHECK(input && !input->text_bounds() && runtime.focused_text_model() == &field);
    runtime.bind_text_edit_action({.key_code = 37, .edit_action = TextEditAction::move_previous});
    runtime.bind_text_edit_action({.key_code = 39, .edit_action = TextEditAction::move_next});

    // No layout: retain the established logical binding, not guessed geometry.
    field.set_selection(2, 2);
    key(37);
    CHECK(field.cursor() == 0);
    key(39);
    CHECK(field.cursor() == 2);
    f.paint(f.app.root);
    CHECK(input->text_bounds());

    // An explicit model override must not borrow this element's layout.
    other.set_selection(2, 2);
    runtime.bind_text_model(id, &other);
    CHECK(runtime.focused_text_model() == &other);
    key(37);
    CHECK(other.cursor() == 0 && field.cursor() == 2);
    CHECK(!runtime.focused_text_ime_rect() && !f.app.root->native->state().ime_text_input_placement);
    key(39);
    CHECK(other.cursor() == 2 && field.cursor() == 2);
    runtime.bind_text_model(id, nullptr);
    CHECK(runtime.focused_text_model() == &field);

    for (auto mods : {KeyboardModifiers{.control = true}, KeyboardModifiers{.alt = true},
                      KeyboardModifiers{.super = true}}) {
      key(37, mods);
      CHECK(field.cursor() == 2);
      key(39, mods);
      CHECK(field.cursor() == 2);
    }
    runtime.bind_text_edit_action({.key_code = 37, .modifiers = {.control = true},
                                   .edit_action = TextEditAction::move_previous});
    key(37, {.control = true});
    CHECK(field.cursor() == 0);
    key(39); // Rightmost edge. Logical fallback would advance to byte 2.
    CHECK(field.cursor() == 0);
    field.set_selection(6, 6);
    key(37); // Leftmost edge. Logical fallback would retreat to byte 4.
    CHECK(field.cursor() == 6);
    key(39);
    CHECK(field.cursor() == 4);

    runtime.register_action("single", [&](const ViewContext&) {
      ++single;
      return EventResult::consumed_event();
    });
    runtime.register_action("sequence", [&](const ViewContext&) {
      ++sequence;
      return EventResult::consumed_event();
    });
    runtime.bind_key({.key_code = 37, .action_name = "single"});
    runtime.bind_key({.action_name = "sequence", .sequence = {{.key_code = 39}, {.key_code = 37}}});
    key(37);
    CHECK(single == 1 && !sequence && field.cursor() == 4);
    key(39); // Waiting for a second chord must not apply either kind of text edit.
    CHECK(single == 1 && !sequence && field.cursor() == 4);
    key(37);
    CHECK(single == 1 && sequence == 1 && field.cursor() == 4 && field.selection().collapsed);
    return field.text() == rtl && other.text() == rtl && !field.can_undo() && !other.can_undo();
  }
};
} // namespace

int main() {
  set_default_text_shaping_backend(TextShapingBackend::deterministic_fallback);
  Probe probe;
  bool passed = false;
  const int status = probe.f.run([&] { passed = probe.exercise(); });
  return status == 0 && passed && !probe.f.errors ? 0 : 1;
}
