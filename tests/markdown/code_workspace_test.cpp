#include "cgpui/markdown/workspace.hpp"
#include "cgpui/ui/paint.hpp"

#include <iostream>
#include <string>
#include <string_view>

#define CHECK(...) do { if (!(__VA_ARGS__)) { std::cerr << __LINE__ << ": " #__VA_ARGS__ "\n"; return 1; } } while (false)

namespace {
using namespace cgpui;
using Text = std::string_view;
constexpr Rect bounds{{}, {1160, 320}};

bool same(Color a, Color b) {
  return a.r == b.r && a.g == b.g && a.b == b.b && a.a == b.a;
}

bool boundary(Text text, std::size_t pos) {
  return pos == text.size() || (pos < text.size() && (text[pos] & 0xc0) != 0x80);
}

// Resolve foreground the way a plain command or a sparse run list would.
// Check the complete token, not just one byte that happens to be colored.
bool both(const PaintList& list, Text line, Text token, Color color, bool different = false) {
  const auto at = line.find(token);
  if (at == Text::npos || token.empty()) return false;
  unsigned panes = 0;
  for (const auto& command : list.commands()) {
    const auto& text = command.text;
    if (command.kind != PaintCommandKind::text || text.content != line) continue;
    const auto side = text.bounds.origin.x < bounds.size.width / 2 ? 1u : 2u;
    if ((panes & side) || text.byte_length != line.size()) return false;
    panes |= side;
    std::size_t last = 0;
    for (const auto& run : text.rich_text_runs) {
      if (run.byte_start < last || run.byte_end <= run.byte_start ||
          !boundary(line, run.byte_start) || !boundary(line, run.byte_end)) {
        std::cerr << "Invalid UTF-8 run in " << line << '\n';
        return false;
      }
      last = run.byte_end;
    }
    for (auto i = at; i < at + token.size(); ++i) {
      auto foreground = text.color;
      for (const auto& run : text.rich_text_runs)
        if (run.byte_start <= i && i < run.byte_end && run.attributes.foreground)
          foreground = *run.attributes.foreground;
      if (same(foreground, color) == different) {
        std::cerr << (side == 1 ? "source" : "preview") << " token " << token
                  << " wrong color at byte " << i << " in " << line << '\n';
        return false;
      }
    }
  }
  if (panes != 3) std::cerr << "Missing source/preview text: " << line << " mask=" << panes << '\n';
  return panes == 3;
}
} // namespace

int main() {
  using namespace cgpui;
  markdown::Workspace workspace;
  auto& editor = workspace.editor();
  const auto& document = editor.document();
  PaintList list;
  const auto paint = [&](const WorkbenchTheme& theme) {
    list.clear();
    if (!workspace.layout(bounds, {1}, theme)) return false;
    workspace.paint(list, theme);
    return !list.commands().empty();
  };
  auto light = workbench_theme({.mode = SystemAppearanceMode::light});
  light.accent = {0.1F, 0.4F, 0.9F};
  light.text_muted = {0.2F, 0.4F, 0.3F};
  const std::string source =
      "```CpP title=sample.cpp\r\n"
      "auto s = \"海🌊 **raw**\"; // 注释\r\n"
      "```\r\n"
      "~~~JsOn\tconfig\n"
      "{\"潮\": 42, \"ok\": true}\n"
      "~~~\n"
      "```unknown cpp\n"
      "return 12; // 普通\n"
      "```";
  CHECK(editor.reset(source) && paint(light));
  const auto cpp = document.line(1), json = document.line(4), unknown = document.line(7);
  CHECK(both(list, cpp, "auto", light.accent));
  CHECK(both(list, cpp, "海🌊 **raw**", light.text, true));
  CHECK(both(list, cpp, "// 注释", light.text_muted));
  CHECK(both(list, json, "潮", light.text, true));
  CHECK(both(list, json, "42", light.text, true));
  CHECK(both(list, json, "true", light.accent));
  CHECK(both(list, unknown, unknown, light.text));
  CHECK(document.source() == source && !editor.can_undo());
  CHECK(paint(light) && !workspace.projected_lines());

  // Keep the same line lengths and body bytes. Only the language has
  // changed; invalidating by body offset alone would leave stale colors.
  CHECK(editor.select(3, 6) && editor.replace("xyz") && paint(light));
  CHECK(workspace.projected_lines() && both(list, document.line(1), document.line(1), light.text));
  CHECK(both(list, document.line(4), "42", light.text, true));
  CHECK(editor.undo() && document.source() == source && paint(light));
  CHECK(workspace.projected_lines() && both(list, document.line(1), "auto", light.accent));

  // Jump directly into an unprojected part of a fence. Both its language
  // declaration and block-comment opener are above the first visible row.
  std::string long_fence = "# Notes\n\n```C++ sample\n/* start\n";
  for (int i = 0; i < 80; ++i) long_fence += "continuation " + std::to_string(i) + "\n";
  long_fence += "return 42; 海\n结束 */ return 123;\nauto after = 9;\n```\n";
  CHECK(editor.reset(long_fence) && editor.find("after") && paint(light));
  CHECK(workspace.first_line() > 3 && workspace.projected_lines() == workspace.visible_lines());
  CHECK(both(list, "return 42; 海", "return 42; 海", light.text_muted));
  CHECK(both(list, "结束 */ return 123;", "结束", light.text_muted));
  CHECK(both(list, "结束 */ return 123;", "return", light.accent));
  CHECK(both(list, "结束 */ return 123;", "123", light.text, true));
  CHECK(both(list, "auto after = 9;", "auto", light.accent));
  CHECK(paint(light) && !workspace.projected_lines());
  auto dark = workbench_theme({.mode = SystemAppearanceMode::dark});
  dark.accent = {0.7F, 0.8F, 0.9F};
  dark.text_muted = {0.6F, 0.6F, 0.6F};
  CHECK(paint(dark) && workspace.projected_lines());
  CHECK(both(list, "return 42; 海", "return", dark.text_muted));
  CHECK(both(list, "结束 */ return 123;", "return", dark.accent));
  CHECK(both(list, "auto after = 9;", "9", dark.text, true));
  CHECK(document.source() == long_fence && !editor.can_undo());
  auto contrast = dark;
  contrast.high_contrast = true;
  CHECK(paint(contrast) && workspace.projected_lines());
  CHECK(both(list, "auto after = 9;", "auto after = 9;", contrast.text));
  CHECK(paint(dark) && both(list, "auto after = 9;", "auto", dark.accent));

  // Keep the exact same viewport and all its line bytes. An edit to the
  // offscreen opener must still change the carried lexer state both ways.
  const auto top = workspace.first_line();
  const auto opener = long_fence.find("/*");
  CHECK(editor.select(opener, opener + 2) && editor.replace("//") && editor.find("after"));
  CHECK(paint(dark) && workspace.first_line() == top && workspace.projected_lines());
  CHECK(both(list, "return 42; 海", "return", dark.accent));
  CHECK(editor.undo() && editor.find("after") && paint(dark));
  CHECK(workspace.first_line() == top && both(list, "return 42; 海", "return", dark.text_muted));
  CHECK(document.source() == long_fence && !editor.can_undo());
  const auto wide = "```cpp\n" + std::string(8000, ' ') + "/* begin\nreturn 0;\n*/ return 2;\n```";
  CHECK(editor.reset(wide) && paint(light));
  CHECK(both(list, "return 0;", "return", light.text_muted));
  CHECK(both(list, "*/ return 2;", "return", light.accent));
  CHECK(editor.select(8007, 8009) && editor.replace("//") && paint(light));
  CHECK(both(list, "return 0;", "return", light.accent));
  return 0;
}
