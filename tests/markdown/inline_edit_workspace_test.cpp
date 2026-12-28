#include "../../examples/markdown/scene.hpp"
#include "cgpui/ui/observation/observer.hpp"
#include "cgpui/ui/paint.hpp"
#include "cgpui/ui/runtime_context.hpp"
#include "cgpui/ui/test_app.hpp"
#include "cgpui/ui/window_runtime.hpp"

#include <algorithm>
#include <iostream>
#include <string>
#include <string_view>
#include <utility>

#define CHECK(...) do { if (!(__VA_ARGS__)) { std::cerr << __LINE__ << ": " #__VA_ARGS__ "\n"; return 1; } } while (false)

int main() {
  using namespace cgpui;
  using enum RichTextDecoration;
  using Text = std::string_view;
  constexpr KeyboardModifiers ctrl{.control = true}, both{.shift = true, .control = true};
  constexpr KeyboardModifiers cmd_shift{.shift = true, .super = true};
  TestApp app;
  FrameObserver observer(app);
  auto scene = lab::markdown::make_markdown();
  auto& w = scene->workspace;
  auto& e = w.editor();
  const auto& d = e.document();
  const std::string word = "海👩‍💻e\u0301";
  CHECK(e.reset(word) && e.select(word.size(), 0) && app.write_to_clipboard("untouched"));
  auto win = app.open_window(WindowOptions{}.size(1120, 680), std::move(scene));
  WorkbenchTheme theme;
  win.window().with_context([&](const WindowRuntimeContext& cx) {
    theme = workbench_theme(cx.runtime.system_appearance());
  });
  const auto key = [&](unsigned code, KeyboardModifiers mods = {}, bool repeat = false) {
    win.dispatch_keystroke({.key_code = code, .modifiers = mods, .repeated = repeat});
    win.draw_frame();
  };
  const auto panes = [&](const std::string& raw, const std::string& rich) {
    const auto frame = observer.latest(win);
    if (!frame || d.source() != raw) return false;
    const auto source = std::ranges::find(frame->nodes, "Markdown source", &NodeSample::name);
    const auto preview = std::ranges::find(frame->nodes, "Markdown preview", &NodeSample::name);
    if (source == frame->nodes.end() || preview == frame->nodes.end()) return false;
    const auto& focus = w.preview_active() ? preview : source;
    return focus->element_id && focus->element_id == frame->input.keyboard_focus_element_owner &&
           source->value == "Line 1 of 1: " + raw && preview->value == "Line 1 of 1: " + rich;
  };
  const auto style = [&](const std::string& marker, bool bold, bool italic, RichTextDecoration decoration = none) {
    if (!panes(marker + word + marker, word) ||
        e.anchor() != marker.size() + word.size() || e.head() != marker.size()) return false;
    PaintList list;
    w.paint(list, theme);
    for (const auto& command : list.commands()) {
      if (command.kind != PaintCommandKind::text || command.text.bounds.origin.x < 560) continue;
      const auto& runs = command.text.rich_text_runs;
      RichTextAttributes expected{.foreground = bold ? theme.accent : theme.text, .decorations = decoration};
      if (bold) expected.font_weight = font_weight_bold;
      if (italic) expected.font_style = FontStyle::italic;
      return command.text.content == word && runs.size() == 1 && !runs[0].byte_start &&
             runs[0].byte_end == word.size() && runs[0].attributes == expected;
    }
    return false;
  };
  win.draw_frame();
  key('B', ctrl);
  CHECK(!w.preview_active() && style("**", true, false));
  key(117);
  key('I', ctrl);
  CHECK(w.preview_active() && style("***", true, true));
  const auto revision = e.revision();
  key('I', ctrl, true);
  key('B', ctrl, true);
  key('X', both, true);
  CHECK(e.revision() == revision && style("***", true, true));
  CHECK(win.dispatch_platform_event(ImeComposition{.text = "hai"}));
  key('B', ctrl);
  key('I', ctrl);
  key('X', both);
  CHECK(w.composing() && e.revision() == revision);
  key(27);
  CHECK(win.dispatch_platform_event(ImeComposition{.phase = ImeCompositionPhase::commit, .text = "迟"}));
  win.draw_frame();
  CHECK(!w.composing() && e.revision() == revision && style("***", true, true));
  key('B', ctrl);
  CHECK(style("*", false, true));
  key('I', ctrl);
  CHECK(style("", false, false));
  key(117);
  key('Z', ctrl);
  CHECK(!w.preview_active() && style("*", false, true));
  key('Z', ctrl);
  CHECK(style("***", true, true));
  key(117);
  key('Y', ctrl);
  CHECK(w.preview_active() && style("*", false, true));
  key('Y', ctrl);
  CHECK(!e.can_redo() && style("", false, false));
  key('X', both);
  CHECK(style("~~", false, false, strikethrough));
  key('X', cmd_shift);
  CHECK(style("", false, false) && app.read_from_clipboard() == "untouched");

  // A shared opener or closer must not consume the surrounding bold.
  for (const bool start : {true, false}) {
    const auto at = start ? 2U : 4U;
    CHECK(e.reset("**a b**") && e.select(at, at + 1));
    key('I', ctrl);
    CHECK(panes(start ? "***a* b**" : "**a *b***", "a b"));
    CHECK(e.anchor() == at + 1 && e.head() == at + 2);
    key('I', ctrl);
    CHECK(panes("**a b**", "a b") && e.anchor() == at && e.head() == at + 1);
  }

  const std::string link = "[" + word + "](docs/a(b).md)";
  CHECK(e.reset(link) && e.select(1 + word.size(), 1));
  key('B', ctrl);
  key('I', ctrl);
  CHECK(panes("[***" + word + "***](docs/a(b).md)", word));
  CHECK(e.head() == 4 && e.anchor() == 4 + word.size());
  key('P', both);
  CHECK(!w.preview_active() && e.anchor() > e.head() &&
        d.source().substr(e.head(), e.anchor() - e.head()) == "docs/a(b).md");
  key('Z', ctrl);
  key('Z', ctrl);
  CHECK(!e.can_undo() && panes(link, word) && e.head() == 1 && e.anchor() == 1 + word.size());

  constexpr Text table = "A | B\n--- | ---\n1 | 2";
  CHECK(e.reset(table) && e.find("A"));
  key(117);
  key(39, both);
  const auto range = e.table_range();
  CHECK(range && e.copy_table_range() == "A\tB");
  key('X', both);
  CHECK(d.source() == "~~A~~ | ~~B~~\n--- | ---\n1 | 2" && e.table_range() == range);
  CHECK(e.copy_table_range() == "~~A~~\t~~B~~" && app.read_from_clipboard() == "untouched");
  key('Z', ctrl);
  CHECK(d.source() == table && e.table_range() == range && !e.can_undo());
  CHECK(app.read_from_clipboard() == "untouched");
  key('X', ctrl);
  CHECK(app.read_from_clipboard() == "A\tB" && e.can_undo());
  return 0;
}
