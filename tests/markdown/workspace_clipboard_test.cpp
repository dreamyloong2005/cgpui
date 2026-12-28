#include "../../examples/markdown/scene.hpp"
#include "cgpui/platform/clipboard.hpp"
#include "cgpui/ui/runtime_context.hpp"
#include "cgpui/ui/test_app.hpp"
#include "cgpui/ui/window_runtime.hpp"

#include <functional>
#include <iostream>
#include <optional>
#include <string>
#include <string_view>

#define CHECK(...) do { if (!(__VA_ARGS__)) { std::cerr << __LINE__ << ": " #__VA_ARGS__ "\n"; return 1; } } while (false)

namespace {
struct ReentrantClipboard final : cgpui::Clipboard {
  std::string text;
  std::function<void()> callback;

  std::optional<std::string> read_text() const override {
    if (callback) callback();
    return text;
  }

  bool write_text(std::string_view value) override {
    text = value;
    if (callback) callback();
    return true;
  }
};
} // namespace

int main() {
  using namespace cgpui;
  ReentrantClipboard clipboard;
  TestApp app;
  auto scene = lab::markdown::make_markdown();
  auto& w = scene->workspace;
  auto& e = w.editor();
  const auto& d = e.document();
  CHECK(e.reset("one two"));
  auto win = app.open_window(WindowOptions{}.size(1120, 680), std::move(scene));
  win.window().with_context([&](const WindowRuntimeContext& cx) { cx.runtime.set_clipboard(&clipboard); });
  win.draw_frame();
  const auto command = [&](unsigned code) {
    win.dispatch_keystroke({.key_code = code, .modifiers = {.control = true}});
    win.draw_frame();
  };

  CHECK(e.select(3, 0));
  clipboard.callback = [&] { (void)e.select(4, 7); };
  command('X');
  CHECK(clipboard.text == "one" && d.source() == "one two" && !e.can_undo());
  CHECK(e.anchor() == 4 && e.head() == 7);
  // The same byte span with a reversed active end is a different target.
  clipboard.callback = [&] { (void)e.select(7, 4); };
  command('V');
  CHECK(e.anchor() == 7 && e.head() == 4 && d.source() == "one two" && !e.can_undo());

  // Reloading a document can leave the same selection and history depth.
  clipboard.callback = [&] { if (e.reset("new doc")) (void)e.select(7, 4); };
  command('X');
  CHECK(clipboard.text == "two" && d.source() == "new doc" && !e.can_undo());
  CHECK(e.anchor() == 7 && e.head() == 4);
  clipboard.callback = [&] { if (e.replace("now")) (void)e.select(7, 4); };
  command('V');
  CHECK(d.source() == "new now" && e.anchor() == 7 && e.head() == 4);
  CHECK(e.undo() && d.source() == "new doc" && !e.can_undo());

  // Even if an undo restores the exact same bytes, leave its redo alone.
  clipboard.callback = [&] { if (e.replace("alt")) (void)e.undo(); };
  command('V');
  CHECK(e.can_redo() && !e.can_undo() && d.source() == "new doc");

  // Focus in the outer dispatch snapshot still names the original pane.
  const auto owner = win.input_state().keyboard_focus_element_owner;
  CHECK(owner);
  clipboard.callback = [&] { win.release_focus(*owner); };
  command('X');
  CHECK(!win.input_state().keyboard_focus_element_owner && d.source() == "new doc" && e.can_redo());
  win.focus(*owner);
  win.draw_frame();
  clipboard.callback = [&] { (void)win.dispatch_platform_event(ImeComposition{.text = "hai"}); };
  command('V');
  CHECK(w.composing() && d.source() == "new doc" && e.can_redo());
  CHECK(win.dispatch_platform_event(ImeComposition{.phase = ImeCompositionPhase::cancel}));
  win.draw_frame();
  clipboard.callback = [&] { win.dispatch_keystroke({.key_code = 'F', .modifiers = {.control = true}}); };
  command('X');
  CHECK(w.search_open() && e.can_redo() && d.source() == "new doc");
  win.dispatch_keystroke({.key_code = 27});
  win.draw_frame();
  CHECK(!w.search_open() && win.input_state().keyboard_focus_element_owner == owner);

  unsigned calls = 0;
  clipboard.callback = [&] {
    if (++calls == 1) win.dispatch_keystroke({.key_code = 'V', .modifiers = {.control = true}});
  };
  command('C');
  CHECK(calls == 1 && clipboard.text == "doc" && d.source() == "new doc" && e.can_redo());
  clipboard.callback = {};
  command('X');
  CHECK(clipboard.text == "doc" && d.source() == "new ");
  command('V');
  CHECK(d.source() == "new doc");

  constexpr std::string_view table = "| A | B |\n| --- | --- |\n| 1 | 2 |";
  CHECK(e.reset(table) && e.find("A"));
  win.dispatch_keystroke({.key_code = 117}); // F6
  win.draw_frame();
  CHECK(w.preview_active() && e.extend_table_range(0, 1));
  const auto a = e.anchor(), b = e.head();
  // Change only the rectangle: both selections have B as their active cell.
  clipboard.callback = [&] {
    if (e.select(a, b)) (void)e.select_table_range(a);
  };
  command('X');
  CHECK(clipboard.text == "A\tB" && d.source() == table && !e.can_undo());
  CHECK(e.anchor() == a && e.head() == b && e.copy_table_range() == "B");
  clipboard.text = "x";
  clipboard.callback = [&] {
    if (e.select(a, b) && e.find("A")) (void)e.extend_table_range(0, 1);
  };
  command('V');
  CHECK(e.anchor() == a && e.head() == b && e.copy_table_range() == "A\tB");
  CHECK(d.source() == table && !e.can_undo());
  clipboard.callback = {};
  command('V');
  CHECK(e.copy_table_range() == "x\tx");
  command('X');
  CHECK(clipboard.text == "x\tx" && e.copy_table_range() == "\t");
  CHECK(e.undo() && e.undo() && !e.can_undo() && d.source() == table);

  // A second window must check its own focus, not the root's. The
  // projection can change during a read without changing the selection.
  auto second = lab::markdown::make_markdown();
  auto& other = second->workspace;
  auto& model = other.editor();
  CHECK(model.reset("abc") && model.select(0, 3));
  auto child = app.open_window(WindowOptions{}.size(1120, 680), std::move(second));
  child.draw_frame();
  clipboard.text = "123";
  clipboard.callback = [&] { child.dispatch_keystroke({.key_code = 117}); };
  child.dispatch_keystroke({.key_code = 'V', .modifiers = {.control = true}});
  child.draw_frame();
  CHECK(other.preview_active() && model.document().source() == "abc" && !model.can_undo());
  clipboard.callback = {};
  child.dispatch_keystroke({.key_code = 'V', .modifiers = {.control = true}});
  child.draw_frame();
  CHECK(model.document().source() == "123" && model.undo() && d.source() == table);
  return 0;
}
