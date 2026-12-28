#include "cgpui/markdown/workspace.hpp"
#include "cgpui/ui/paint.hpp"
#include "cgpui/ui/runtime_context.hpp"
#include "cgpui/ui/test_app.hpp"

#include <iostream>
#include <map>
#include <memory>
#include <string>
#include <utility>

#define CHECK(...) do { if (!(__VA_ARGS__)) { std::cerr << __LINE__ << ": " #__VA_ARGS__ "\n"; return 1; } } while (false)

namespace {
using namespace cgpui;

struct TableView final : View {
  markdown::Workspace workspace;
  WorkbenchTheme theme = workbench_theme({.mode = SystemAppearanceMode::light});
  bool ready = false;
  std::map<std::string, Point> cells;
  std::map<std::string, Rect> clips;
  std::map<std::string, Rect> source_lines;

  AnyElement render(ViewContext& cx) override {
    const bool first = !ready;
    ready = workspace.layout({{}, cx.viewport_size}, cx.scale, theme);
    WidgetTreeBuilder builder(cx);
    workspace.append_elements(builder, builder.root(), first);
    builder.install(cx);
    workspace.sync_focus(cx);
    return {};
  }
  void paint(PaintList& list, Size viewport) override {
    workspace.paint(list, theme);
    cells.clear();
    clips.clear();
    source_lines.clear();
    // Derive hits from the actual preview runs, not a duplicated width calculation.
    for (const auto& cmd : list.commands()) {
      if (cmd.kind != PaintCommandKind::text) continue;
      const auto p = cmd.text.bounds.origin;
      if (p.x > viewport.width / 2) cells[cmd.text.content] = {p.x + 0.5F, p.y + 7};
      else source_lines[cmd.text.content] = cmd.text.bounds;
      if (cmd.clip_rect && cmd.clip_rect->origin.x > viewport.width / 2)
        clips[cmd.text.content] = *cmd.clip_rect;
    }
  }
  EventResult handle_event(const PlatformEvent& event, const ViewContext& cx) override {
    return workspace.handle_event(event, cx);
  }
};
} // namespace

int main() {
  using namespace cgpui;
  using markdown::TableAlignment;
  const std::string original =
      "| Name | Measurement | Note |\r\n"
      "| :--- | ---: | :---: |\r\n"
      "| East pier | 7 | salt |\r\n"
      "| W | 42 |   |\r\n"
      "| **B** | 3 | bay |\r\n"
      "| [X](shore) | 4 | sand |";
  TestApp app;
  auto root = std::make_unique<TableView>();
  CHECK(root->workspace.editor().reset(original));
  auto win = app.open_window(WindowOptions{}.size(1280, 360), std::move(root));
  auto& view = *win.root_view_as<TableView>();
  auto& w = view.workspace;
  auto& e = w.editor();
  const auto& d = e.document();
  const auto& cells = view.cells;
  const auto selected = [&] { return d.source().substr(e.anchor(), e.head() - e.anchor()); };
  const auto key = [&](unsigned code, bool control = true, bool shift = true) {
    win.dispatch_keystroke({.key_code = code, .modifiers = {.shift = shift, .control = control}});
    win.draw_frame();
  };
  const auto click = [&](Point p) {
    win.dispatch_pointer_button(MouseButton::left, true, p);
    win.dispatch_pointer_button(MouseButton::left, false, p);
    win.draw_frame();
  };
  win.draw_frame();
  const auto source = win.input_state().keyboard_focus_element_owner;
  CHECK(view.ready && source && !w.preview_active() && cells.contains("7"));
  const auto right = cells.at("7");
  click(right);
  const auto preview = win.input_state().keyboard_focus_element_owner;
  CHECK(preview && preview != source && w.preview_active());
  CHECK(e.table_cell() && e.table_cell()->row == 1 && e.table_cell()->column == 1);
  key('E');
  CHECK(selected() == "7" && e.table_alignment() == TableAlignment::right);
  CHECK(win.dispatch_platform_event(KeyboardKey{.key_code = 'L',
      .modifiers = {.shift = true, .control = true}, .repeated = true}));
  CHECK(d.source() == original && selected() == "7" && !e.can_undo());
  key('L');
  CHECK(selected() == "7" && e.table_alignment() == TableAlignment::left);
  CHECK(d.line(1) == "| :--- | :--- | :---: |" && cells.contains("7"));
  const auto left = cells.at("7");
  key('C');
  CHECK(selected() == "7" && e.table_alignment() == TableAlignment::center);
  CHECK(d.line(1) == "| :--- | :---: | :---: |" && cells.contains("7"));
  const auto center = cells.at("7");
  CHECK(left.x < center.x && center.x < right.x);
  key('D');
  CHECK(selected() == "7" && e.table_alignment() == TableAlignment::automatic);
  CHECK(d.line(1) == "| :--- | --- | :---: |");
  key('R');
  CHECK(selected() == "7" && e.table_alignment() == TableAlignment::right);
  CHECK(d.source() == original && cells.contains("East pier"));

  // The center-aligned origin now lies in the right-aligned cell's left padding.
  const auto east = cells.at("East pier");
  win.dispatch_pointer_button(MouseButton::left, true, east);
  win.dispatch_pointer_move(center);
  win.dispatch_pointer_button(MouseButton::left, false, center);
  win.draw_frame();
  CHECK(selected() == "East pier | ");
  click(center);
  CHECK(e.head() == original.find('7') && e.anchor() == e.head());
  key('E');
  CHECK(selected() == "7" && win.dispatch_platform_event(ImeComposition{.text = "hai"}));
  CHECK(cells.contains("hai") && !cells.contains("7") && cells.contains("East pier") && cells.contains("salt"));
  const auto salt = cells.at("salt");
  const std::string draft(32, 'W');
  CHECK(win.dispatch_platform_event(ImeComposition{.text = draft,
      .preedit_cursor_begin = 32, .preedit_cursor_end = 32}));
  CHECK(view.clips.contains(draft) && cells.contains("East pier") && cells.contains("salt"));
  const auto clip = view.clips.at(draft);
  CHECK(clip.origin.x > east.x && clip.size.width > 0 && clip.origin.x + clip.size.width < salt.x);
  CHECK(cells.at("East pier").x == east.x && cells.at("salt").x == salt.x && !cells.contains("7"));
  key('L');
  CHECK(w.composing() && d.source() == original && selected() == "7");
  CHECK(win.dispatch_platform_event(ImeComposition{.phase = ImeCompositionPhase::commit, .text = "海湾"}));
  CHECK(!w.composing() && d.line(2) == "| East pier | 海湾 | salt |");
  key('Z', true, false);
  CHECK(d.source() == original && selected() == "7");
  CHECK(cells.contains("salt") && cells.contains("42"));
  click({cells.at("salt").x, cells.at("42").y});
  CHECK(e.table_cell() && e.table_cell()->row == 2 && e.table_cell()->column == 2);
  const auto blank = original.rfind("|   |") + 2;
  CHECK(e.head() == blank && e.anchor() == blank);
  CHECK(win.dispatch_platform_event(TextInput{.text = "潮"}));
  CHECK(d.line(3) == "| W | 42 | 潮  |");
  key('Z', true, false);
  CHECK(d.source() == original && e.head() == blank);

  // A hit past the last visible glyph belongs inside the closing markup.
  CHECK(cells.contains("B") && cells.contains("X"));
  const auto padding = (east.x + left.x) * 0.5F;
  click({padding, cells.at("B").y});
  CHECK(e.head() == original.find("B**") + 1 && e.anchor() == e.head());
  CHECK(win.dispatch_platform_event(TextInput{.text = "!"}));
  CHECK(d.line(4) == "| **B!** | 3 | bay |");
  key('Z', true, false);
  click({padding, cells.at("X").y});
  CHECK(e.head() == original.find("](shore)") && e.anchor() == e.head());
  CHECK(win.dispatch_platform_event(TextInput{.text = "!"}));
  CHECK(d.line(5) == "| [X!](shore) | 4 | sand |");
  key('Z', true, false);
  click({cells.at("salt").x, cells.at("42").y});
  CHECK(d.source() == original && e.head() == blank);
  CHECK(win.input_state().keyboard_focus_element_owner == preview);
  key(117, false, false); // F6
  CHECK(!w.preview_active() && win.input_state().keyboard_focus_element_owner == source);
  for (const auto code : {'L', 'R', 'D', 'C'}) {
    key(code);
    CHECK(d.source() == original && e.head() == blank && e.anchor() == blank);
  }

  // A source draft can be wider than its pane. Pan the draft, but do
  // not transfer its width to a cached row when the IME cancels.
  w.set_table_sizing(markdown::TableSizing::adaptive);
  std::string large = original;
  for (int i = 0; i < 150; ++i) large += "\n| a | b | c |";
  CHECK(e.reset(large));
  const auto pos = d.line_start(2);
  const std::string line(d.line(2));
  CHECK(e.select(pos + line.size(), pos));
  win.draw_frame();
  const auto& lines = view.source_lines;
  CHECK(lines.contains(line));
  const auto normal = lines.at(line);
  const std::string wide(128, 'W');
  CHECK(win.dispatch_platform_event(ImeComposition{.text = wide,
      .preedit_cursor_begin = 128, .preedit_cursor_end = 128}));
  CHECK(w.composing() && lines.contains(wide) && lines.at(wide).origin.x < normal.origin.x);
  CHECK(lines.at(wide).size.width > normal.size.width && lines.at(wide).size.height == normal.size.height);
  CHECK(win.dispatch_platform_event(ImeComposition{.phase = ImeCompositionPhase::cancel}));
  CHECK(!w.composing() && d.source() == large && !e.can_undo());
  CHECK(lines.contains(line) && lines.at(line).size.width == normal.size.width);
  // A neighbouring edit reuses this row under a new table ID.
  CHECK(e.find("42") && win.dispatch_platform_event(TextInput{.text = "99"}));
  CHECK(w.projected_lines() == 1 && d.line(3) == "| W | 99 |   |");
  CHECK(lines.contains(line) && lines.at(line).size.width == normal.size.width);
  return 0;
}
