#include "cgpui/markdown/workspace.hpp"
#include "../support/search_clipboard_close.hpp"
#include "cgpui/ui/observation/observer.hpp"
#include "cgpui/ui/runtime_context.hpp"
#include "cgpui/ui/test_app.hpp"

#include <algorithm>
#include <functional>
#include <iostream>
#include <memory>
#include <string>
#include <string_view>
#include <utility>

#define CHECK(...) do { if (!(__VA_ARGS__)) { std::cerr << __LINE__ << ": " #__VA_ARGS__ "\n"; return 1; } } while (false)

namespace {
using namespace cgpui;

struct EdgeView final : View {
  markdown::Workspace workspace;
  WorkbenchTheme theme = workbench_theme({.mode = SystemAppearanceMode::light});
  std::function<void()> on_draft;
  unsigned renders = 0;
  bool first_visible = false, last_visible = false;

  AnyElement render(ViewContext& cx) override {
    WidgetTreeBuilder tree(cx);
    if (workspace.layout({{}, cx.viewport_size}, cx.scale, theme))
      workspace.append_elements(tree, tree.root(), !renders);
    ++renders;
    tree.install(cx);
    workspace.sync_focus(cx);
    return {};
  }
  void paint(PaintList& list, Size size) override {
    workspace.paint(list, theme);
    first_visible = last_visible = false;
    for (const auto& cmd : list.commands()) {
      if (cmd.kind != PaintCommandKind::text || !cmd.clip_rect ||
          cmd.clip_rect->origin.x <= size.width / 2 || !contains(*cmd.clip_rect, cmd.text.bounds.origin)) continue;
      if (cmd.text.content == "A") first_visible = true;
      if (cmd.text.content == "H") last_visible = true;
    }
  }
  EventResult handle_event(const PlatformEvent& event, const ViewContext& cx) override {
    const auto result = workspace.handle_event(event, cx);
    // Reenter via the runtime's accessibility route before it redraws the
    // editor. The button callback is still the one from before preedit.
    if (on_draft && workspace.composing()) std::exchange(on_draft, nullptr)();
    return result;
  }
};
} // namespace

int main() {
  TestApp app;
  FrameObserver observer(app);
  auto win = app.open_window(WindowOptions{}.size(1120, 500), std::make_unique<EdgeView>());
  auto& view = *win.root_view_as<EdgeView>();
  auto& w = view.workspace;
  auto& e = w.editor();
  const auto& doc = e.document();
  const auto key = [&](unsigned code, bool ctrl = false) {
    win.dispatch_keystroke({.key_code = code, .modifiers = {.control = ctrl}});
    win.draw_frame();
  };
  const auto node = [&](std::string_view name) {
    const auto frame = observer.latest(win);
    if (!frame) return NodeSample{};
    const auto it = std::ranges::find(frame->nodes, name, &NodeSample::name);
    return it == frame->nodes.end() ? NodeSample{} : *it;
  };
  const auto invoke = [&](std::string_view name) {
    const auto target = node(name);
    return target.role == AccessibilityRole::button && target.element_id &&
           win.dispatch_platform_event(AccessibilityActionRequested{
               .kind = AccessibilityActionKind::invoke, .element_id = target.element_id->value});
  };
  const auto click_left = [&](std::string_view name) {
    const auto bounds = node(name).bounds;
    if (!bounds) return false;
    const Point p{bounds->origin.x + 8, bounds->origin.y + 18};
    win.dispatch_pointer_button(MouseButton::left, true, p);
    win.dispatch_pointer_button(MouseButton::left, false, p);
    win.draw_frame();
    return true;
  };
  constexpr std::string_view original = "海 与 海";
  CHECK(e.reset(original) && e.find("海"));
  win.draw_frame();
  key('F', true);
  CHECK(w.search_open() && node("Markdown find").value == "海");
  CHECK(app.write_to_clipboard("line\r\nbreak"));
  key('V', true);
  CHECK(node("Markdown find").value == "海");
  CHECK(win.dispatch_platform_event(TextInput{"\xed\xa0\x80"}));
  CHECK(win.dispatch_platform_event(TextInput{std::string(4094, 'x') + "海"}));
  CHECK(node("Markdown find").value == "海");
  key('H', true);
  CHECK(win.dispatch_platform_event(TextInput{"湾"}) && node("Markdown replacement").value == "湾");
  CHECK(click_left("Markdown source") && e.head() == 0 && e.anchor() == 0);

  const auto frame = view.renders;
  bool sent = false;
  view.on_draft = [&] { sent = view.renders == frame && invoke("Replace all"); };
  CHECK(win.dispatch_platform_event(ImeComposition{.text = "hai"}));
  CHECK(sent && w.composing() && doc.source() == original && !e.can_undo());
  CHECK(invoke("Next match") && w.composing() && !e.anchor() && !e.head());
  CHECK(invoke("Close search") && w.search_open() && w.composing());

  // Ordinary typing must not consume the cancelled IME's terminal event.
  key(27);
  CHECK(!w.composing() && w.search_open() && win.dispatch_platform_event(TextInput{"x"}));
  CHECK(win.dispatch_platform_event(ImeDeleteSurroundingText{.before_length = 1}));
  CHECK(win.dispatch_platform_event(ImeComposition{.phase = ImeCompositionPhase::commit, .text = "late"}));
  CHECK(doc.source() == "x海 与 海" && e.history_bytes() == 1 && e.head() == 1);
  key('Z', true);
  CHECK(doc.source() == original && !e.can_undo());
  CHECK(win.dispatch_platform_event(ImeComposition{.text = "wan"}));
  key(27);
  CHECK(win.dispatch_platform_event(TextInput{"y"}));
  CHECK(win.dispatch_platform_event(TextInput{.text = "late", .composed = true}));
  CHECK(doc.source() == "y海 与 海" && e.head() == 1);
  key('Z', true);
  // Positive control: the same action really does edit both matches.
  CHECK(invoke("Replace all") && doc.source() == "湾 与 湾");
  CHECK(invoke("Close search") && !w.search_open());

  // Reveal the last column in a narrow preview. Once the entire table
  // fits, both painting and hit testing must forget that old pan.
  CHECK(e.reset("A|B|C|D|E|F|G|H\n---|---|---|---|---|---|---|---") && e.find("H"));
  win.simulate_resize({540, 320}, {1});
  win.draw_frame();
  key(117);
  CHECK(w.preview_active() && !view.first_visible && view.last_visible);
  CHECK(e.table_cell() && e.table_cell()->column == 7);
  win.simulate_resize({1536, 320}, {1});
  win.draw_frame();
  CHECK(view.first_visible && view.last_visible);
  CHECK(click_left("Markdown preview") && e.table_cell() && e.table_cell()->column == 0);
  CHECK(!e.anchor() && !e.head() && !e.can_undo());
  key('H', true);
  CHECK(w.search_open() && node("Markdown replacement").value == "湾");
  CHECK(cgpui_test::close_during_paste(win) && !w.search_open());
  key('H', true);
  CHECK(w.search_open() && node("Markdown replacement").value == "湾");
  return 0;
}
