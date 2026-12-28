#include "../../examples/markdown/scene.hpp"
#include "cgpui/ui/observation/observer.hpp"
#include "cgpui/ui/test_app.hpp"

#include <algorithm>
#include <iostream>
#include <string>

#define CHECK(...) do { if (!(__VA_ARGS__)) { std::cerr << __LINE__ << ": " #__VA_ARGS__ "\n"; return 1; } } while (false)

int main() {
  using namespace cgpui;
  using Text = std::string_view;
  constexpr KeyboardModifiers both{.shift = true, .control = true};
  constexpr KeyboardModifiers cmd{.shift = true, .super = true};
  constexpr Text original =
      "# 海湾 [**潮汐** 图](charts/a(b).md)![*图* 例](图例.png)\r\n"
      "A | B\n--- | ---\n`[fake](x)` | [港口](port.md)\n"
      "\n> - [x] [Link](https://example.invalid/no-request)\n"
      "```\n[plain](code)\n```\n"
      "![bad](two words) and \\[literal](x)";
  TestApp app;
  FrameObserver observer(app);
  auto scene = lab::markdown::make_markdown();
  auto& w = scene->workspace;
  auto& e = w.editor();
  const auto& doc = e.document();
  const auto point = [&](Text needle) {
    const auto at = doc.source().find(needle);
    return at != Text::npos && e.select(at, at);
  };
  CHECK(e.reset(original) && point("潮汐"));
  auto win = app.open_window(WindowOptions{}.size(1120, 720), std::move(scene));
  const auto key = [&](unsigned code, KeyboardModifiers mods = {}, bool repeat = false) {
    win.dispatch_keystroke({.key_code = code, .modifiers = mods, .repeated = repeat});
    win.draw_frame();
  };
  const auto selected = [&](Text value, bool reverse = false) {
    const auto pos = doc.source().find(value);
    const auto frame = observer.latest(win);
    if (!frame || pos == Text::npos || w.preview_active()) return false;
    const auto raw = std::ranges::find(frame->nodes, "Markdown source", &NodeSample::name);
    return raw != frame->nodes.end() && raw->element_id && raw->element_id == frame->input.keyboard_focus_element_owner &&
           e.anchor() == (reverse ? pos + value.size() : pos) && e.head() == (reverse ? pos : pos + value.size());
  };
  win.draw_frame();
  key('P', both);
  CHECK(!w.preview_active() && e.head() == original.find("潮汐"));
  key(117);
  key('P', both, true);
  CHECK(w.preview_has_destination() && e.head() == original.find("潮汐"));
  key('P', both);
  CHECK(selected("charts/a(b).md") && !e.can_undo() && doc.source() == original);
  CHECK(win.dispatch_platform_event(TextInput{.text = "local/新版.md"}));
  CHECK(doc.source().contains("[**潮汐** 图](local/新版.md)![*图* 例](图例.png)"));
  key('Z', {.control = true});
  CHECK(selected("charts/a(b).md") && !e.can_undo() && e.can_redo() && doc.source() == original);
  // The generated [img] marker starts exactly at the preceding link's right edge.
  CHECK(point("![*"));
  key(117);
  key('P', cmd);
  CHECK(selected("图例.png") && e.can_redo());
  CHECK(e.select(original.find("例]") + Text("例").size(), original.find("图* 例")));
  key(117);
  key('P', both);
  CHECK(selected("图例.png", true) && e.can_redo());
  CHECK(point("港口"));
  key(117);
  CHECK(e.select_table_cell() && e.extend_table_range(0, -1));
  win.draw_frame();
  key('P', both);
  CHECK(w.preview_active() && e.table_range() && !w.preview_has_destination());
  key(27);
  CHECK(point("港口"));
  win.draw_frame();
  key('P', both);
  CHECK(selected("port.md"));
  CHECK(point("Link"));
  key(117);
  CHECK(win.dispatch_platform_event(ImeComposition{.text = "draft"}));
  key('P', both);
  CHECK(w.composing() && w.preview_active() && e.head() == original.find("Link"));
  key(27);
  key('P', both);
  CHECK(selected("https://example.invalid/no-request") && doc.source() == original);
  key(117);
  CHECK(e.select(original.find("潮汐"), original.find("例]")));
  win.draw_frame();
  key('P', both);
  CHECK(w.preview_active() && e.anchor() == original.find("潮汐") && e.head() == original.find("例]"));
  for (const auto* needle : {"fake", "plain", "bad", "literal"}) {
    CHECK(point(needle));
    win.draw_frame();
    key('P', both);
    CHECK(w.preview_active() && e.head() == original.find(needle) && e.can_redo());
  }
  const auto wide = std::string(4096, 'W') + "[hidden](x)";
  CHECK(e.reset(wide) && point("hidden"));
  win.draw_frame();
  key('P', both);
  CHECK(w.preview_active() && e.head() == wide.find("hidden") && !e.can_undo());
  // A new block at the same offset can have identical bytes inside a
  // fence. Never use the previous frame's destination before relayout.
  CHECK(e.reset("abc\n[Label](url)") && point("Label"));
  win.draw_frame();
  CHECK(w.preview_has_destination());
  CHECK(e.select(0, 3) && e.replace("```") && point("Label"));
  CHECK(!w.preview_has_destination());
  key('P', both);
  CHECK(w.preview_active() && e.head() == doc.source().find("Label") && !w.preview_has_destination());
  return 0;
}
