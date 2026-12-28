#include "scene.hpp"

#include "cgpui/ui/paint.hpp"
#include "cgpui/ui/runtime_context.hpp"
#include "cgpui/ui/widget_tree.hpp"
#include "cgpui/ui/window_runtime.hpp"

#include <algorithm>
#include <string>

namespace lab::markdown {
using namespace cgpui;
namespace {

std::string notebook() {
  // 14 opening blocks, five per station, one final paragraph. The source
  // includes actual multi-line tables and fences rather than padded rows.
  std::string text =
      "# North Sound  /  Tide survey\n"
      "Dawn watch at **Beacon Point** · 06:40 local\n"
      "\n"
      "> A pale line of foam marks the outgoing tide.\n"
      "\n"
      "## Before departure\n"
      "- [x] Check the [tide chart](charts/tide.md)\n"
      "- [ ] Photograph the *outer reef* at low water\n"
      "\n"
      "Station | Depth | Visibility\n"
      ":--- | ---: | ---:\n"
      "East pier | 3.4 m | Clear\n"
      "South buoy | 8.1 m | Haze\n"
      "\n"
      "```cpp\n"
      "auto depth = sounding - tide;\n"
      "```\n"
      "![海湾 · North Sound](sketch.png)\n"
      "\n";
  for (int station = 1; station <= 1997; ++station) {
    text += "## Station " + std::to_string(station) + "\n";
    text += station % 2 ? "Sheltered water · light **sea breeze**\n" : "Open channel · swells from the *west*\n";
    text += "- Depth: `" + std::to_string(2 + station % 13) + " m`\n";
    text += station % 3 ? "- [x] Sample sealed\n\n" : "- [ ] Repeat the sounding\n\n";
  }
  text += "End of log · Return to Beacon Point.";
  return text;
}

std::string number(std::size_t value) {
  auto text = std::to_string(value);
  for (auto end = text.size(); end > 3; end -= 3) text.insert(end - 3, 1, ',');
  return text;
}
} // namespace

std::unique_ptr<Scene> make_markdown() { return std::make_unique<Scene>(); }

Scene::Scene() : loaded_(workspace.editor().reset(notebook())) {}

AnyElement Scene::render(ViewContext& cx) {
  theme_ = workbench_theme(cx.runtime.system_appearance());
  const auto [w, h] = cx.viewport_size;
  ready = loaded_ && workspace.layout({{24, 118}, {w - 48, h - 178}}, cx.scale, theme_);
  WidgetTreeBuilder builder(cx);
  workspace.append_elements(builder, builder.root(), first_);
  builder.install(cx);
  workspace.sync_focus(cx);
  first_ = !ready;
  return {};
}

void Scene::paint(PaintList& list, Size size) {
  const auto& t = theme_;
  const auto [w, h] = size;
  list.fill_rect({{}, size}, t.surface_alt);
  if (!ready) {
    list.fill_text({{20, 20}, {340, 28}}, t.text,
                   loaded_ ? "Resize to at least 588 × 358" : "Failed to load notebook", t.font, 15);
    return;
  }
  list.fill_rounded_rect({{23, 20}, {36, 39}}, t.accent, BorderRadii::all(8));
  for (int i = 0; i < 3; ++i)
    list.fill_rounded_rect({{31, 30.0F + 8 * i}, {i == 2 ? 12.0F : 20.0F, 3}},
                           t.accent_text, BorderRadii::all(1.5F));
  list.fill_text({{74, 14}, {140, 29}}, t.text, local_ ? "Markdown" : "Field notes", t.font, 21);
  list.fill_text({{75, 43}, {140, 21}}, t.text_muted, local_ ? "Local file · UTF-8" : "north-sound.md", t.font, 13);

  const auto& editor = workspace.editor();
  const auto& doc = editor.document();
  struct Metric { const char* label; std::size_t count; };
  const Metric metrics[]{{"Blocks", doc.blocks().size()}, {"Reparsed", doc.parsed_blocks()},
                         {"Visible lines", workspace.visible_lines()}, {"History (B)", editor.history_bytes()}};
  const auto step = (w - 228) / 4;
  for (int i = 0; i < 4; ++i) {
    const auto x = 210 + step * i;
    list.fill_rect({{x, 21}, {1, 38}}, t.divider);
    list.fill_text({{x + 12, 16}, {step - 13, 20}}, t.text_muted, metrics[i].label, t.font, 12);
    list.fill_text({{x + 12, 37}, {step - 13, 23}}, t.text, number(metrics[i].count), t.font, 17);
  }

  list.fill_stroked_rounded_rect({{16, 77}, {w - 32, h - 129}}, t.surface, BorderRadii::all(12), t.border, 1);
  const auto tab = [&](float x, const char* title, bool active) {
    const auto ink = active ? t.accent : t.text_muted;
    list.fill_rounded_rect({{x, 94}, {7, 7}}, active ? ink : t.divider, BorderRadii::all(4));
    list.fill_text({{x + 15, 87}, {105, 24}}, ink, title, t.font, 15);
    if (active) list.fill_rounded_rect({{x, 113}, {76, 2}}, ink, BorderRadii::all(1));
  };
  tab(35, "Source", !workspace.preview_active());
  tab(w / 2 + 16, "Preview", workspace.preview_active());
  list.fill_text({{w - 143, 89}, {112, 20}}, t.text_muted,
                 "Line  " + number(workspace.first_line() + 1), t.font, 13);
  workspace.paint(list, t);

  const auto width = w - 52 - (status_.empty() ? 0 : 260);
  std::string hint = width >= 780
      ? "F6  Switch pane     Ctrl+F / H  Find / replace     Ctrl+B / I  Style     Ctrl+Shift+X  Strike     Ctrl+Z / Y  History"
      : width >= 510 ? "F6   Switch pane       Ctrl+F / H   Find / replace       Ctrl+Z / Y   History"
                     : "F6   Switch pane      Ctrl+F   Find";
  if (const auto view = workspace.source_window()) {
    hint = "Source window   " + number(view->begin) + ".." + number(view->end) +
           "  /  " + number(view->line_bytes) + " B";
    if (width >= 510) hint += "       Home / End   Line edges";
  } else if (const bool url = workspace.preview_has_destination(), label = workspace.preview_has_label(); url || label) {
    hint = label && url ? "Ctrl+Shift:   N   Label     P   Destination"
                        : label ? "Ctrl+Shift+N   Select label" : "Ctrl+Shift+P   Edit destination";
  } else if (workspace.preview_active() && editor.table_cell()) {
    hint = width >= 780
        ? "Ctrl+← / →   Cells     Ctrl+Enter   Row     Ctrl+Shift:   Arrows   Range     L / C / R / D   Align     Enter / Del   Column"
        : width >= 510 ? "Ctrl+← / →   Cells     Ctrl+Shift+Arrows   Range     Ctrl+Enter   Row"
                       : "Ctrl+Shift+Arrows   Range";
    if (editor.table_range()) hint = width >= 780
        ? "Ctrl+B / I   Style cells     Ctrl+Shift+X   Strike     Ctrl+C / X / V   TSV     Delete   Clear cells     Esc   Exit range"
        : width >= 510 ? "Ctrl+B / I   Style     Ctrl+Shift+X   Strike     Ctrl+C / V   TSV     Esc   Exit"
                       : "Ctrl+B / I   Style     Esc   Exit";
  } else if (workspace.preview_active() && !workspace.search_open()) {
    const auto block = doc.block_at(doc.line_start(doc.line_at(std::min(editor.anchor(), editor.head()))));
    using cgpui::markdown::BlockKind;
    if (block && (block->kind == BlockKind::list || block->kind == BlockKind::quote))
      hint = width >= 780
          ? "Enter   Continue / exit     Ctrl+J   Indent     Ctrl+K   Quote     +Shift   Reverse     Ctrl+Shift+T   Toggle tasks"
          : width >= 510 ? "Enter   Continue / exit     Ctrl+J   Indent     Ctrl+K   Quote"
                         : "Ctrl+J   Indent     Ctrl+K   Quote";
    else if (block && block->kind == BlockKind::fence)
      hint = "Ctrl+Shift+G   Remove code fence     Ctrl+Z   Undo";
    else if (width >= 780)
      hint = "F6  Switch pane     Ctrl+B / I  Style     Ctrl+Shift:  X  Strike    H  Heading    G  Code block     Ctrl+F / H  Find / replace";
    else hint = "F6   Switch pane     Ctrl+Shift+H   Heading";
  }
  list.fill_text({{26, h - 36}, {width, 22}}, t.text_muted, hint, t.font, 13);
  if (!status_.empty())
    list.fill_text({{w - 276, h - 36}, {250, 22}}, t.accent, status_, t.font, 13);
}

EventResult Scene::handle_event(const PlatformEvent& event, const ViewContext& cx) {
  if (const auto* key = std::get_if<KeyboardKey>(&event);
      ready && key && key->key_code == 'S' && key->action == KeyAction::pressed &&
      !key->modifiers.alt && !key->modifiers.shift && (key->modifiers.control || key->modifiers.super)) {
    if (!key->repeated) export_copy();
    cx.request_render();
    return EventResult::consumed_event();
  }
  return workspace.handle_event(event, cx);
}
} // namespace lab::markdown
