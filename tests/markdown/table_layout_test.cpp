#include "cgpui/markdown/workspace.hpp"
#include "cgpui/renderer/text/text_rich_text.hpp"
#include "cgpui/ui/paint.hpp"

#include <cmath>
#include <iostream>
#include <optional>
#include <string>
#include <string_view>

#define CHECK(...) do { if (!(__VA_ARGS__)) { std::cerr << __LINE__ << ": " #__VA_ARGS__ "\n"; return 1; } } while (false)

namespace {
using namespace cgpui;
using CellText = std::string_view;

bool close_to(float a, float b) { return std::abs(a - b) < 0.05F; }

// Bounds can include spare layout width. Compare actual text advances.
float edge(const TextPaint& t, float fraction = 1) {
  const auto size = measure_rich_text(t.content, t.rich_text_runs, t.font, t.font_size, t.scale).logical_size;
  return t.bounds.origin.x + fraction * size.width;
}

struct Columns {
  float left, center, right;

  bool matches(const std::optional<Columns>& other) const {
    return other && close_to(left, other->left) && close_to(center, other->center) &&
           close_to(right, other->right);
  }
};

struct Page {
  markdown::Workspace workspace;
  WorkbenchTheme theme = workbench_theme({.mode = SystemAppearanceMode::light});
  PaintList list;
  float split = 0;

  bool paint(float scale, float width = 1536) {
    split = width / 2;
    list.clear();
    list.set_scale({scale});
    if (!workspace.layout({{}, {width, 200}}, {scale}, theme)) return false;
    workspace.paint(list, theme);
    const auto& doc = workspace.editor().document();
    auto source = workspace.first_line();
    unsigned bars = 0, rules = 0;
    for (const auto& command : list.commands()) {
      if (command.kind == PaintCommandKind::solid_rect) {
        const auto rect = command.solid_rect.rect;
        if (rect.origin.x < split) continue;
        if (rect.size.width <= 3 && rect.size.height > 6) ++bars;
        if (rect.size.height <= 3 && rect.size.width > 6) ++rules;
      }
      if (command.kind != PaintCommandKind::text) continue;
      const auto& text = command.text;
      if (text.bounds.origin.x < split) {
        if (text.content != doc.line(source++)) return false;
        continue;
      }
      if (!command.clip_rect || command.clip_rect->origin.x < split ||
          text.content.contains("│") || text.content.contains("───") ||
          text.content.contains("---") || text.scale.value != scale ||
          text.lines.size() > 1) return false;
    }
    return source == workspace.first_line() + workspace.visible_lines() &&
           bars >= 2 && (workspace.first_line() > 1 || rules > 0);
  }

  const TextPaint* cell(CellText content) const {
    for (const auto& command : list.commands()) {
      if (command.kind == PaintCommandKind::text && command.text.bounds.origin.x >= split &&
          command.text.content == content) return &command.text;
    }
    return nullptr;
  }

  // The rule spans the full inner width, even if the widest cell has
  // never been visible. Measure that label directly in its expected font.
  bool rule_width(unsigned column, CellText label, FontDescriptor font, float scale) const {
    const auto width = measure_text(label, font, 14, {scale}).logical_size.width;
    for (const auto& command : list.commands()) {
      if (command.kind != PaintCommandKind::solid_rect) continue;
      const auto& rect = command.solid_rect.rect;
      if (rect.origin.x < split || rect.size.width <= 6 || rect.size.height != 1) continue;
      if (!column) return close_to(rect.size.width, width);
      --column;
    }
    return false;
  }

  std::optional<Columns> columns(CellText a, CellText b, CellText c) const {
    const auto* l = cell(a);
    const auto* m = cell(b);
    const auto* r = cell(c);
    if (!l || !m || !r || !close_to(l->bounds.origin.y, m->bounds.origin.y) ||
        !close_to(m->bounds.origin.y, r->bounds.origin.y) ||
        edge(*l) >= m->bounds.origin.x || edge(*m) >= r->bounds.origin.x) return {};
    return Columns{l->bounds.origin.x, edge(*m, 0.5F), edge(*r)};
  }
};
} // namespace

int main() {
  Page page;
  auto& w = page.workspace;
  auto& e = w.editor();
  page.theme.text.r = 0.1F;
  page.theme.accent.r = 0.8F;
  // The widest left and middle cells never share a viewport.
  std::string source =
      "| **Ocean station** | Zone | Depth |\r\n"
      "| :--- | :---: | ---: |\r\n"
      "| 甲\\|海 | 帆**潮** | 9 |\r\n"
      "| 乙 |   | 100.05 |\r\n";
  for (int i = 0; i < 40; ++i) source += "| f | m | 0 |\n";
  source += "| 岸 | ***Distant observatory*** | 12 |\n| 终 | Q | 81 |";
  CHECK(e.reset(source));
  // Count blank cells too, but the alignment line has no measured content.
  const auto all_cells = 3 * (e.document().line_count() - 1);
  const auto header = [&] { return page.columns("Ocean station", "Zone", "Depth"); };
  const auto body = [&] { return page.columns("甲|海", "帆潮", "9"); };
  const auto tail = [&] { return page.columns("终", "Q", "81"); };
  for (const float scale : {1.0F, 1.5F, 2.0F}) {
    CHECK(e.select(0, 0) && page.paint(scale) && !w.first_line());
    CHECK(w.measured_table_cells() == all_cells); // Cold block or changed DPI.
    const auto top = header();
    CHECK(top && top->matches(body()));
    auto strong = page.theme.font;
    strong.weight = font_weight_bold;
    CHECK(page.rule_width(0, "Ocean station", strong, scale));
    strong.style = FontStyle::italic;
    CHECK(!page.cell("Distant observatory") && page.rule_width(1, "Distant observatory", strong, scale));
    const auto* blank_left = page.cell("乙");
    const auto* blank_right = page.cell("100.05");
    CHECK(blank_left && blank_right && close_to(blank_left->bounds.origin.x, top->left) &&
          close_to(edge(*blank_right), top->right));
    const auto& runs = page.cell("帆潮")->rich_text_runs;
    CHECK(runs.size() == 2 && runs[0].byte_start == 0 && runs[0].byte_end == CellText("帆").size());
    CHECK(runs[1].byte_start == runs[0].byte_end && runs[1].byte_end == CellText("帆潮").size());
    CHECK(runs[0].attributes.foreground && runs[0].attributes.foreground->r == page.theme.text.r);
    CHECK(runs[1].attributes.foreground && runs[1].attributes.foreground->r == page.theme.accent.r);
    CHECK(!runs[0].attributes.font_weight && runs[1].attributes.font_weight == font_weight_bold);
    CHECK(page.paint(scale) && !w.projected_lines() && top->matches(body()));
    CHECK(!w.measured_table_cells());
    const auto next = e.document().line_start(w.visible_lines());
    CHECK(e.select(next, next) && page.paint(scale) && w.first_line() == 1);
    CHECK(w.projected_lines() == 1 && w.measured_table_cells() == 3);
    CHECK(e.find("终") && page.paint(scale) && w.first_line() > 3 && !page.cell("Zone"));
    CHECK(w.measured_table_cells() == 3 * w.visible_lines());
    CHECK(top->matches(tail()) && top->matches(page.columns("岸", "Distant observatory", "12")));
    const auto* wide = page.cell("Distant observatory");
    CHECK(wide && close_to(wide->bounds.size.width, measure_text(wide->content, strong, 14, {scale}).logical_size.width + 4));
    CHECK(page.paint(scale) && !w.measured_table_cells() && top->matches(tail()));
  }

  // The visible source bytes don't change when the offscreen header grows.
  const auto first = w.first_line();
  const auto before = tail();
  CHECK(before && e.find("Ocean station") && e.replace("Ocean station WWWWWWWWWWWW"));
  CHECK(e.find("终") && page.paint(2) && w.first_line() == first);
  CHECK(w.measured_table_cells() == all_cells);
  const auto after = tail();
  CHECK(after && close_to(after->left, before->left) && after->center > before->center + 20);
  CHECK(close_to(after->right - before->right, after->center - before->center));
  CHECK(e.undo() && e.find("终") && page.paint(2) && before->matches(tail()));
  // A same-length change to the hidden rule changes alignment but neither
  // content nor the geometry of the neighbouring columns.
  CHECK(e.find(":---:") && e.replace(":----") && e.find("终") && page.paint(2));
  CHECK(w.measured_table_cells() == all_cells);
  const auto changed = tail();
  CHECK(changed && close_to(changed->left, before->left) &&
        close_to(changed->right, before->right) && changed->center < before->center);
  const auto* short_name = page.cell("Q");
  const auto* long_name = page.cell("Distant observatory");
  CHECK(short_name && long_name && close_to(short_name->bounds.origin.x, long_name->bounds.origin.x));
  CHECK(e.undo() && e.find("终") && page.paint(2) && before->matches(tail()));
  CHECK(e.select(0, 0) && page.paint(2, 540));
  CHECK(w.measured_table_cells() == 3 * (w.visible_lines() - 1));
  const auto narrow = header();
  CHECK(narrow && narrow->matches(body()));
  CHECK(e.document().source() == source && !e.can_undo());
  return 0;
}
