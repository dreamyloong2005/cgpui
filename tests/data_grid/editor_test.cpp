#include "cgpui/data_grid/editor.hpp"
#include "cgpui/ui/runtime_context.hpp"
#include "cgpui/ui/test_app.hpp"

#include <iostream>

#define CHECK(x) do { if (!(x)) { std::cerr << __LINE__ << ": " #x "\n"; return 1; } } while (false)

namespace {
using namespace cgpui;

struct EditorView final : View {
  GridEditor editor{{733, 5}, "Original"};
  Rect cell{{12, 30}, {100, 32}};
  bool submit = false;
  bool caret = false;
  std::string painted;

  AnyElement render(ViewContext& cx) override {
    editor.layout(cell, cx);
    return {};
  }
  void paint(PaintList& list, Size) override {
    painted.clear();
    caret = false;
    editor.paint(list, {});
    for (const auto& command : list.commands()) {
      if (command.kind == PaintCommandKind::text) painted = command.text.content;
      if (command.kind == PaintCommandKind::text_caret)
        caret = command.clip_rect && contains(cell, command.text_caret.rect.origin);
    }
  }
  EventResult handle_event(const PlatformEvent& event, const ViewContext& cx) override {
    const auto result = editor.handle_event(event, cx);
    if (!result.consumed) {
      if (const auto* key = std::get_if<KeyboardKey>(&event); key && key->key_code == 13)
        submit = true;
      if (std::holds_alternative<PointerScrolled>(event)) editor.dismiss(cx);
    }
    return result;
  }
};
} // namespace

int main() {
  using namespace cgpui;
  TestApp app;
  auto window = app.open_window(WindowOptions{}.size(340, 220), std::make_unique<EditorView>());
  window.draw_frame();
  auto& view = *window.root_view_as<EditorView>();
  auto& editor = view.editor;
  CHECK(editor.key().row == 733 && editor.key().column == 5);
  CHECK(view.painted == "Original");
  const auto key = [&](unsigned code, bool control = false) {
    window.dispatch_keystroke({.key_code = code, .modifiers = {.control = control}});
  };
  const ImeComposition preedit{.text = "zhong", .preedit_cursor_begin = 5, .preedit_cursor_end = 5};
  CHECK(window.dispatch_platform_event(preedit));
  key(13);
  key(8);
  window.draw_frame();
  CHECK(!view.submit && editor.composing() && editor.text() == "Original");
  CHECK(view.painted == "zhong" && view.caret);
  key(27);
  CHECK(!editor.composing() && editor.text() == "Original");
  CHECK(window.dispatch_platform_event(preedit));
  CHECK(window.dispatch_platform_event(ImeComposition{.phase = ImeCompositionPhase::cancel}));
  CHECK(!editor.composing() && editor.text() == "Original");
  CHECK(window.dispatch_platform_event(preedit));
  CHECK(window.dispatch_platform_event(ImeComposition{.phase = ImeCompositionPhase::commit,
                                                     .text = "中文"}));
  CHECK(!editor.composing() && editor.text() == "中文");
  key('Z', true);
  CHECK(editor.text() == "Original");
  key('Y', true);
  CHECK(editor.text() == "中文");
  CHECK(window.dispatch_platform_event(ImeDeleteSurroundingText{.before_length = 1}));
  CHECK(editor.text() == "中");
  key('A', true);
  key('X', true);
  CHECK(editor.text().empty() && app.read_from_clipboard() == "中");
  key('V', true);
  CHECK(editor.text() == "中");
  CHECK(app.write_to_clipboard("bad\tpaste"));
  key('V', true);
  CHECK(editor.text() == "中");
  key('A', true);
  key(35);
  CHECK(window.dispatch_platform_event(TextInput{.text = "文"}));
  CHECK(editor.text() == "中文");
  key(8);
  CHECK(editor.text() == "中");
  CHECK(window.dispatch_platform_event(TextInput{.text = std::string(128, 'W')}));
  window.simulate_resize({680, 440}, DpiScale{2});
  window.draw_frame();
  CHECK(view.caret && view.painted == editor.text());
  key(36);
  window.draw_frame();
  CHECK(view.caret);
  key(13);
  CHECK(view.submit);
  const auto saved = editor.text();
  CHECK(window.dispatch_platform_event(preedit));
  window.dispatch_pointer_scroll({0, 1}, {16, 35});
  CHECK(!editor.composing());
  CHECK(window.dispatch_platform_event(ImeComposition{.phase = ImeCompositionPhase::commit,
                                                     .text = "迟到"}));
  window.draw_frame();
  CHECK(editor.text() == saved && view.painted.empty() && !view.caret);
  return 0;
}
