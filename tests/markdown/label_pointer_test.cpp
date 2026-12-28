#include "../../examples/markdown/scene.hpp"
#include "cgpui/renderer/text/text_rich_text.hpp"
#include "cgpui/ui/paint.hpp"
#include "cgpui/ui/test_app.hpp"

#include <iostream>
#include <stdexcept>

#define CHECK(...) do { if (!(__VA_ARGS__)) { std::cerr << __LINE__ << ": " #__VA_ARGS__ "\n"; return 1; } } while (false)

int main() {
  using namespace cgpui;
  using Text = std::string_view;
  TestApp app;
  auto win = app.open_window(WindowOptions{}.size(1120, 720), lab::markdown::make_markdown());
  auto& w = win.root_view_as<lab::markdown::Scene>()->workspace;
  auto& e = w.editor();
  const auto& doc = e.document();
  const auto point = [&](Text text, std::size_t byte) {
    PaintList list;
    w.paint(list, workbench_theme({}));
    for (const auto& cmd : list.commands()) {
      const auto& t = cmd.text;
      if (cmd.kind != PaintCommandKind::text || t.bounds.origin.x < 560 || t.content != text) continue;
      const auto measured = measure_rich_text(t.content, t.rich_text_runs, t.font, t.font_size, t.scale);
      for (float x = 0; x < t.bounds.size.width; x += 0.5F) {
        const Point p{t.bounds.origin.x + x, t.bounds.origin.y + 7};
        if (hit_test_text_position(measured, t.bounds, p).byte_offset == byte) return p;
      }
    }
    throw std::runtime_error("unreachable display byte: " + std::string(text));
  };
  const auto drag = [&](Point from, Point to) {
    win.dispatch_pointer_button(MouseButton::left, true, from);
    win.dispatch_pointer_move(to);
    win.draw_frame();
    win.dispatch_pointer_button(MouseButton::left, false, to);
    win.draw_frame();
  };
  struct Case { Text raw, text, selected; };
  for (const Case c : {
      Case{"[A](u)[B](v)", "AB", "A"},
      Case{"[**Sail**](a(b))![boat](b)", "Sail[img] boat", "Sail"},
      Case{"- [x] [tide](local.md)", "☑ tide", "tide"},
      Case{"![bay](file) chart", "[img] bay chart", "bay"},
      Case{"A | B\n---|---\n[sea](u)next | x", "seanext", "sea"},
  }) {
    CHECK(e.reset(c.raw));
    win.draw_frame();
    const auto left = point(c.text, c.text.find(c.selected));
    const auto right = point(c.text, c.text.find(c.selected) + c.selected.size());
    const auto start = c.raw.find(c.selected), end = start + c.selected.size();
    for (bool reverse : {false, true}) {
      if (reverse) drag(right, left);
      else drag(left, right);
      if (e.anchor() != (reverse ? end : start) || e.head() != (reverse ? start : end)) {
        std::cerr << c.raw << " expected label " << start << ".." << end
                  << " got " << e.anchor() << ".." << e.head() << '\n';
        return 2;
      }
      CHECK(w.preview_has_destination() && !e.can_undo());
      CHECK(win.dispatch_platform_event(TextInput{.text = "海"}));
      CHECK(doc.source() == std::string(c.raw).replace(start, c.selected.size(), "海"));
      CHECK(e.undo() && doc.source() == c.raw);
      win.draw_frame();
    }
  }
  // Reverse, cross the original press, then return to it. Its affinity
  // changes during the drag but the original byte must not drift.
  CHECK(e.reset("[A](u)[B](v)"));
  win.draw_frame();
  const auto a = point("AB", 0), b = point("AB", 1), c = point("AB", 2);
  win.dispatch_pointer_button(MouseButton::left, true, b);
  win.dispatch_pointer_move(a);
  CHECK(e.anchor() == 2 && e.head() == 1);
  win.dispatch_pointer_move(c);
  CHECK(e.anchor() == 7 && e.head() == 8);
  win.dispatch_pointer_button(MouseButton::left, false, b);
  CHECK(e.anchor() == 7 && e.head() == 7);
  // The left neighbour's selection must not steal the invisible '['.
  // Covering several complete links instead owns their complete markup.
  struct Edges { Text raw, text, selection, expected; };
  for (const Edges item : {
      Edges{"go[North](n)", "goNorth", "go", "X[North](n)"},
      Edges{"[a](u)[b](v)!", "ab!", "ab", "X!"},
      Edges{"[a](u) end", "a end", "a e", "Xnd"},
      Edges{"go [a](u)!", "go a!", " a", "goX!"},
      Edges{"[**bold** and *slant*](u)", "bold and slant", "bold and slant", "[X](u)"},
      Edges{R"([a\]b](u))", "a]b", "a]b", "[X](u)"},
      Edges{"![alt](img)!", "[img] alt!", "[img] alt", "![X](img)!"},
      Edges{"go![alt](img)", "go[img] alt", "go[img] ", "X![alt](img)"},
      Edges{R"([\]](u))", "]", "]", "[X](u)"},
  }) {
    CHECK(e.reset(item.raw));
    win.draw_frame();
    const auto offset = item.text.find(item.selection);
    const auto start = point(item.text, offset);
    const auto end = point(item.text, offset + item.selection.size());
    for (bool reverse : {false, true}) {
      if (reverse) drag(end, start);
      else drag(start, end);
      CHECK(win.dispatch_platform_event(TextInput{.text = "X"}));
      if (doc.source() != item.expected) {
        std::cerr << item.raw << " expected " << item.expected << " got " << doc.source() << '\n';
        return 3;
      }
      CHECK(e.undo() && doc.source() == item.raw);
      win.draw_frame();
    }
  }
  // A single source splice cannot cut into two distinct links. Clip
  // partial drags to the side of the anchor, with matching highlight.
  CHECK(e.reset("[ab](u)[cd](v)"));
  win.draw_frame();
  const auto one = point("abcd", 1), three = point("abcd", 3);
  drag(one, three);
  CHECK(e.anchor() == 2 && e.head() == 3);
  drag(three, one);
  CHECK(e.anchor() == 9 && e.head() == 8);
  CHECK(e.reset("[**a**bc](u)"));
  win.draw_frame();
  drag(point("abc", 0), point("abc", 2));
  CHECK(e.anchor() == 3 && e.head() == 4);
  CHECK(e.reset("[Start](u)\n[Stop](v)"));
  win.draw_frame();
  const auto first = point("Start", 0), last = point("Stop", 4);
  for (bool reverse : {false, true}) {
    if (reverse) drag(last, first);
    else drag(first, last);
    CHECK(e.anchor() == (reverse ? doc.source().size() : 0));
    CHECK(e.head() == (reverse ? 0 : doc.source().size()));
    CHECK(win.dispatch_platform_event(TextInput{.text = "X"}));
    CHECK(doc.source() == "X" && e.undo());
    win.draw_frame();
  }
  return 0;
}
