#include "../../examples/markdown/scene.hpp"
#include "cgpui/ui/test_app.hpp"

#include <iostream>
#include <string>

#define CHECK(x) do { if (!(x)) { std::cerr << __LINE__ << ": " #x "\n"; return 1; } } while (false)

int main() {
  using namespace cgpui;
  using Text = std::string_view;
  TestApp app;
  auto win = app.open_window(WindowOptions{}.size(1120, 680), lab::markdown::make_markdown());
  auto& w = win.root_view_as<lab::markdown::Scene>()->workspace;
  auto& editor = w.editor();
  const auto& doc = editor.document();
  const auto key = [&](unsigned code, bool shift = false) {
    win.dispatch_keystroke({.key_code = code, .modifiers = {.shift = shift, .control = code == 'Z'}});
    win.draw_frame();
  };
  win.draw_frame();
  key(117);
  CHECK(w.preview_active());
  // A click after the last glyph can leave the caret inside an emphasis
  // run inside a label. Never detach that run, its URL or closing hashes.
  constexpr Text title = "  ## [**海湾**](a(b))\t###  ";
  const auto start = title.find("海"), end = start + Text("海湾").size();
  for (Text ending : {"\n", "\r\n", "\r"}) {
    const auto prefix = "intro\n" + std::string(title);
    const auto raw = prefix + std::string(ending) + "tail";
    CHECK(editor.reset(raw) && editor.select(6 + end, 6 + end));
    win.draw_frame();
    key(13);
    CHECK(doc.source() == prefix + std::string(ending) + std::string(ending) + "tail");
    CHECK(editor.head() == doc.line_start(2) && editor.history_bytes() == ending.size());
    key('Z');
    CHECK(doc.source() == raw && editor.head() == 6 + end && !editor.can_undo());
    CHECK(editor.select(6 + start, 6 + start));
    key(8);
    CHECK(doc.source() == "intro\n  [**海湾**](a(b))  " + std::string(ending) + "tail");
    CHECK(editor.head() == doc.source().find("海"));
    key('Z');
    CHECK(doc.source() == raw && editor.head() == 6 + start && !editor.can_undo());
  }

  // End of file borrows the last physical separator. A source edit
  // between layout and key dispatch must not use a stale visible row.
  CHECK(editor.reset("first\r\n### a") && editor.select(12, 12));
  win.draw_frame();
  CHECK(editor.reset("first\r\n# **x** ##") && editor.select(12, 12));
  key(13);
  CHECK(doc.source() == "first\r\n# **x** ##\r\n" && editor.head() == doc.source().size());
  key('Z');
  CHECK(editor.head() == 12 && doc.source() == "first\r\n# **x** ##");
  key(13, true);
  CHECK(doc.source() == "first\r\n# **x\r\n** ##");
  key('Z');
  key(117);
  key(13);
  CHECK(!w.preview_active() && doc.source() == "first\r\n# **x\r\n** ##");
  key('Z');
  key(117);
  CHECK(editor.reset("## ###") && editor.select(3, 3));
  win.draw_frame();
  key(13);
  CHECK(doc.source().empty() && !editor.head() && editor.history_bytes() == 6);
  key('Z');
  CHECK(doc.source() == "## ###" && editor.head() == 3);
  for (Text unsafe : {"# ~~~cpp", "# - item", "# > example", "# ---|---\n---|---"}) {
    CHECK(editor.reset(unsafe) && editor.select(2, 2));
    win.draw_frame();
    key(8);
    CHECK(doc.source() == unsafe && editor.head() == 2 && !editor.can_undo());
  }
  // Selections and ordinary middle-of-line input retain raw semantics.
  CHECK(editor.reset("## abc") && editor.select(4, 4));
  win.draw_frame();
  key(13);
  CHECK(doc.source() == "## a\nbc");
  key('Z');
  CHECK(editor.select(6, 3));
  key(8);
  CHECK(doc.source() == "## ");
  return 0;
}
