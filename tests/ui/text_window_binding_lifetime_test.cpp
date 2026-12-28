// Simulated TestApp events exercise the auxiliary window's dynamic tree.
#include "runtime_window_lifecycle_test_support.hpp"
#include "cgpui/ui/keyed_widget_tree.hpp"
#include "cgpui/ui/test_app.hpp"

#include <iostream>
#include <memory>

namespace {
using namespace cgpui;

#define CHECK(...) do { if (!(__VA_ARGS__)) { std::cerr << __LINE__ << ": " #__VA_ARGS__ "\n"; return 1; } } while (false)

enum class Retirement { remove, change_role, forget };

struct Fixture {
  TextModel root{"parent"}, model{"a"}, fresh{"b"};
  KeyedWidgetTree tree;

  int exercise(const ViewContext& cx, const TestAppWindow& child, Retirement retirement) {
    auto& runtime = cx.runtime;
    CHECK(cx.window_runtime_id == child.runtime_id());
    CHECK(cx.window_runtime_id != runtime.root_window_runtime_id());
    ElementId leaf;
    const auto install = [&](AccessibilityRole role, bool enabled = true) {
      KeyedWidget nodes[]{{.key = "field", .node = {
          .role = role, .bounds = {{10, 10}, {170, 30}}, .focusable = true,
          .hit_testable = true, .enabled = enabled}, .id_out = &leaf}};
      return tree.install(cx, nodes);
    };
    constexpr auto field = AccessibilityRole::text_input;
    CHECK(install(field) && leaf.value);
    const auto original = leaf;

    // The root deliberately owns the same numeric id and an independent preedit.
    runtime.bind_text_model(original, &root);
    runtime.request_keyboard_focus(original);
    root.set_selection(1, 4);
    root.set_composition_text("root-draft");
    const auto root_unchanged = [&] {
      return runtime.input_state().keyboard_focus_element_owner == original &&
          runtime.focused_text_model() == &root && root.text() == "parent" &&
          root.selection_anchor() == 1 && root.selection_head() == 4 &&
          root.composition_text() == "root-draft" && !root.can_undo();
    };
    const auto rejects_edits = [&](ElementId id) {
      const auto revision = model.edit_history_status().revision;
      const auto anchor = model.selection_anchor(), head = model.selection_head();
      child.focus(id);
      bool invoked = false;
      CHECK(!cx.mutate_focused_text_model([&](TextModel&) { invoked = true; }) && !invoked);
      CHECK(child.dispatch_platform_event(TextInput{.text = "!"}));
      CHECK(child.dispatch_platform_event(ImeComposition{.text = "late"}));
      CHECK(!model.has_composition() && root_unchanged());
      CHECK(child.dispatch_platform_event(
          ImeComposition{.phase = ImeCompositionPhase::commit, .text = "late"}));
      CHECK(!model.has_composition() && model.edit_history_status().revision == revision);
      CHECK(model.selection_anchor() == anchor && model.selection_head() == head);
      child.release_focus(id);
      CHECK(root_unchanged());
      return 0;
    };

    cx.bind_text_model(original, &model);
    child.focus(original);
    CHECK(child.dispatch_platform_event(ImeComposition{.text = "draft"}));
    CHECK(install(field) && leaf == original && model.composition_text() == "draft");
    CHECK(child.input_state().keyboard_focus_element_owner == original && root_unchanged());
    CHECK(install(field, false) && leaf == original);
    CHECK(!child.input_state().keyboard_focus_element_owner && !model.has_composition());
    CHECK(rejects_edits(original) == 0 && model.text() == "a" && !model.can_undo());

    // Disabling suspends input, but re-enabling needs no new bind.
    CHECK(install(field) && leaf == original);
    child.focus(original);
    TextModel* observed = nullptr;
    CHECK(cx.mutate_focused_text_model([&](TextModel& value) { observed = &value; }));
    CHECK(observed == &model && child.dispatch_platform_event(TextInput{.text = "!"}));
    CHECK(model.text() == "a!" && root_unchanged());
    CHECK(child.dispatch_platform_event(ImeComposition{.text = "retire"}));
    CHECK(model.composition_text() == "retire");

    if (retirement == Retirement::remove) {
      CHECK(tree.install(cx, {}));
    } else if (retirement == Retirement::change_role) {
      CHECK(install(AccessibilityRole::button) && leaf.value && leaf != original);
    } else {
      tree.forget("field");
      tree.retire_forgotten_leaves(cx); // Before a replacement frame exists.
    }
    CHECK(!child.input_state().keyboard_focus_element_owner && !model.has_composition());
    CHECK(rejects_edits(original) == 0 && model.text() == "a!");
    if (retirement == Retirement::change_role) CHECK(rejects_edits(leaf) == 0);

    const auto previous = leaf;
    CHECK(install(field) && leaf.value && leaf != original && leaf != previous);
    CHECK(rejects_edits(leaf) == 0);
    cx.bind_text_model(leaf, &fresh);
    child.focus(leaf);
    CHECK(child.dispatch_platform_event(TextInput{.text = "?"}));
    CHECK(fresh.text() == "b?" && model.text() == "a!" && root_unchanged());
    return 0;
  }
};
} // namespace

int main() {
  for (auto retirement : {Retirement::remove, Retirement::change_role, Retirement::forget}) {
    Fixture fixture;
    TestApp app;
    const auto child = app.open_window(WindowOptions{}.size(320, 120),
                                       std::make_unique<runtime_window_test::View>());
    child.draw_frame();
    int result = 2;
    child.window().with_context([&](const ViewContext& cx) {
      result = fixture.exercise(cx, child, retirement);
    });
    CHECK(result == 0);
  }
  return 0;
}
