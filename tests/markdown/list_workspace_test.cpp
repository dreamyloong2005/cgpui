#include "../../examples/markdown/scene.hpp"
#include "cgpui/ui/observation/observer.hpp"
#include "cgpui/ui/test_app.hpp"

#include <algorithm>
#include <iostream>
#include <string_view>
#include <utility>

#define CHECK(...) do { if (!(__VA_ARGS__)) { std::cerr << __LINE__ << ": " #__VA_ARGS__ "\n"; return 1; } } while (false)

int main() {
  using namespace cgpui;
  using Text = std::string_view;
  constexpr KeyboardModifiers ctrl{.control = true}, shift{.shift = true};
  constexpr Text original = "intro\n009) [X] 海**湾**\r\ntail";
  constexpr Text split = "intro\n009) [X] 海\r\n010) [ ] **湾**\r\ntail";
  TestApp app;
  FrameObserver observer(app);
  auto scene = lab::markdown::make_markdown();
  auto& w = scene->workspace;
  auto& e = w.editor();
  const auto& d = e.document();
  const auto caret = [&](std::size_t at) { return e.anchor() == at && e.head() == at; };
  CHECK(e.reset(original) && e.select(original.find("**"), original.find("**")));
  auto win = app.open_window(WindowOptions{}.size(1120, 680), std::move(scene));
  const auto key = [&](unsigned code, KeyboardModifiers mods = {}) {
    win.dispatch_keystroke({.key_code = code, .modifiers = mods});
    win.draw_frame();
  };
  const auto panes = [&](Text raw, Text rich) {
    const auto frame = observer.latest(win);
    if (!frame) return false;
    const auto source = std::ranges::find(frame->nodes, "Markdown source", &NodeSample::name);
    const auto preview = std::ranges::find(frame->nodes, "Markdown preview", &NodeSample::name);
    return source != frame->nodes.end() && preview != frame->nodes.end() &&
           source->value == raw && preview->value == rich;
  };
  win.draw_frame();
  CHECK(!w.preview_active() && panes("Line 2 of 3: 009) [X] 海**湾**", "Line 2 of 3: 009) ☑ 海湾"));
  key(117); // F6
  CHECK(w.preview_active() && win.dispatch_platform_event(ImeComposition{.text = "chao"}));
  key(13);
  key(8);
  CHECK(w.composing() && d.source() == original && !e.can_undo());
  key(27);
  CHECK(win.dispatch_platform_event(ImeComposition{.phase = ImeCompositionPhase::commit, .text = "late"}));
  CHECK(!w.composing() && d.source() == original && caret(original.find("**")));

  // Use this item's CRLF, not the first newline of the document. Keep
  // the checked state on the first half and the inline markup on the second.
  key(13);
  CHECK(d.source() == split && caret(split.find("**")));
  CHECK(panes("Line 3 of 4: 010) [ ] **湾**", "Line 3 of 4: 010) ☐ 湾"));
  key(117);
  key('Z', ctrl);
  CHECK(!w.preview_active() && d.source() == original && caret(original.find("**")) && !e.can_undo());
  key('Y', ctrl);
  CHECK(d.source() == split && caret(split.find("**")));
  key(117);
  key(8);
  CHECK(d.source() == "intro\n009) [X] 海\r\n**湾**\r\ntail" && caret(d.line_start(2)));
  CHECK(panes("Line 3 of 4: **湾**", "Line 3 of 4: 湾"));
  key('Z', ctrl);
  CHECK(d.source() == split && caret(split.find("**")));

  // The final line has no terminator: borrow its predecessor's CR.
  CHECK(e.reset("first\nnext\r- [x] 🌊"));
  key(35, ctrl);
  key(13);
  CHECK(d.source() == "first\nnext\r- [x] 🌊\r- [ ] " && caret(d.source().size()));
  key(13);
  CHECK(d.source() == "first\nnext\r- [x] 🌊\r" && caret(d.source().size()));
  key('Z', ctrl);
  CHECK(d.line(3) == "- [ ] " && caret(d.source().size()));
  key('Z', ctrl);
  CHECK(d.source() == "first\nnext\r- [x] 🌊" && !e.can_undo());

  CHECK(e.reset("> > 港湾") && e.select(4, 4));
  key(8);
  CHECK(d.source() == "> 港湾" && caret(2));
  CHECK(panes("Line 1 of 1: > 港湾", "Line 1 of 1: │ 港湾"));
  key(35);
  key(13);
  CHECK(d.source() == "> 港湾\n> " && caret(d.source().size()));
  key(13);
  CHECK(d.source() == "> 港湾\n");

  // A plain selection is a raw replacement, unlike a cut inside markup.
  CHECK(e.reset("- abc") && e.select(4, 3));
  key(13);
  CHECK(d.source() == "- a\nc" && caret(4));
  key('Z', ctrl);
  CHECK(e.anchor() == 4 && e.head() == 3);
  key(35);
  key(13, shift);
  CHECK(d.source() == "- abc\n");
  key('Z', ctrl);
  key(117);
  key(13);
  CHECK(!w.preview_active() && d.source() == "- abc\n");
  CHECK(e.reset("```\n- [x] literal\n```"));
  key(117);
  key(40);
  key(35);
  key(13);
  CHECK(w.preview_active() && d.source() == "```\n- [x] literal\n\n```");

  // A click beyond the label targets the end of the source link, not
  // the hidden closing bracket. The same holds for empty checkbox padding.
  constexpr Text link = "- [X] [map](local.md)";
  CHECK(e.reset(link));
  win.draw_frame();
  const auto click_end = [&](float y) {
    win.dispatch_pointer_button(MouseButton::left, true, {940, y});
    win.dispatch_pointer_button(MouseButton::left, false, {940, y});
    win.draw_frame();
  };
  click_end(137);
  CHECK(w.preview_active() && caret(link.size()));
  key(13);
  CHECK(d.source() == "- [X] [map](local.md)\n- [ ] ");
  key(36);
  click_end(164);
  CHECK(caret(d.source().size()));
  key(13);
  CHECK(d.source() == "- [X] [map](local.md)\n");
  return 0;
}
