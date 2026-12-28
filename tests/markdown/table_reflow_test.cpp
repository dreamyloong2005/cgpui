#include "cgpui/markdown/workspace.hpp"
#include "cgpui/ui/paint.hpp"

#include <cmath>
#include <iostream>
#include <string>
#include <string_view>

#define CHECK(x) do { if (!(x)) { std::cerr << __LINE__ << ": " #x "\n"; return false; } } while (false)

namespace {
using namespace cgpui;

bool close(float a, float b) { return std::abs(a - b) < 0.05F; }

bool same(Rect a, Rect b) {
  return close(a.origin.x, b.origin.x) && close(a.origin.y, b.origin.y) &&
         close(a.size.width, b.size.width) && close(a.size.height, b.size.height);
}

bool matches(const PaintList& actual, const PaintList& fresh) {
  const auto a = actual.commands(), b = fresh.commands();
  CHECK(a.size() == b.size());
  for (std::size_t i = 0; i < a.size(); ++i) {
    CHECK(a[i].kind == b[i].kind);
    if (a[i].kind == PaintCommandKind::text) {
      CHECK(a[i].text.content == b[i].text.content);
      CHECK(same(a[i].text.bounds, b[i].text.bounds));
      const auto& left = a[i].text.rich_text_runs;
      const auto& right = b[i].text.rich_text_runs;
      CHECK(left.size() == right.size());
      for (std::size_t j = 0; j < left.size(); ++j) {
        CHECK(left[j].byte_start == right[j].byte_start && left[j].byte_end == right[j].byte_end);
        CHECK(left[j].attributes == right[j].attributes);
      }
    } else if (a[i].kind == PaintCommandKind::solid_rect) {
      CHECK(same(a[i].solid_rect.rect, b[i].solid_rect.rect));
    } else if (a[i].kind == PaintCommandKind::text_selection) {
      CHECK(same(a[i].text_selection.rect, b[i].text_selection.rect));
    }
  }
  return true;
}

struct Page {
  markdown::Workspace workspace;
  WorkbenchTheme theme = workbench_theme({.mode = SystemAppearanceMode::light});
  PaintList list;

  bool draw(std::size_t lines, std::size_t cells) {
    list.clear();
    CHECK(workspace.layout({{}, {1536, 200}}, {1}, theme));
    CHECK(!workspace.first_line() && workspace.visible_lines() == 6);
    workspace.paint(list, theme);
    if (workspace.projected_lines() != lines || workspace.measured_table_cells() != cells) {
      std::cerr << "projected=" << workspace.projected_lines() << " measured="
                << workspace.measured_table_cells() << " expected=" << lines << '/' << cells << '\n';
      return false;
    }
    return true;
  }

  bool verify(std::string_view expected, std::size_t lines = 1, std::size_t cells = 2) {
    const auto& editor = workspace.editor();
    CHECK(editor.document().source() == expected);
    Page fresh;
    fresh.workspace.set_table_sizing(markdown::TableSizing::adaptive);
    auto& reference = fresh.workspace.editor();
    CHECK(reference.reset(expected) && reference.select(editor.anchor(), editor.head()));
    CHECK(fresh.draw(6, 10));
    CHECK(draw(lines, cells) && matches(list, fresh.list));
    CHECK(draw(0, 0) && matches(list, fresh.list));
    return true;
  }

  float x(std::string_view label) const {
    for (const auto& c : list.commands())
      if (c.kind == PaintCommandKind::text && c.text.bounds.origin.x >= 768 && c.text.content == label)
        return c.text.bounds.origin.x;
    return -1;
  }
};

bool reflow() {
  Page page;
  page.workspace.set_table_sizing(markdown::TableSizing::adaptive);
  auto& editor = page.workspace.editor();
  std::string source = "| Port | Value |\r\n| :--- | --- |\r\n";
  for (int i = 0; i < 10'000; ++i) {
    auto name = std::string(1 + i % 3, 'A');
    if (i == 3) name = "West station ";
    if (i == 4) name = "Eastern observatory ";
    source += "| " + name + std::to_string(i) + " | v" + std::to_string(i) + " |\r\n";
  }
  CHECK(editor.reset(source) && page.verify(source, 6, 10));
  const auto a = page.x("A0"), b = page.x("v0");
  CHECK(a > 0 && b > a && close(b, page.x("Value")));

  // Lengthening one cell changes all subsequent source offsets and the
  // origin of the second column, but not its glyph advances.
  const auto at = source.find("AA1");
  CHECK(editor.select(at + 3, at) && editor.replace("WWWWWWWWWWWWWWWW"));
  CHECK(page.verify(std::string(source).replace(at, 3, "WWWWWWWWWWWWWWWW")));
  CHECK(page.x("v0") > b && close(page.x("v0"), page.x("v3")));
  CHECK(editor.undo() && page.verify(source) && close(page.x("v0"), b));

  // The row displaced by the new blank row was the widest on screen.
  // Removing an existing row instead reveals an even wider unseen one.
  const auto begin = source.rfind("| ", at), next = source.find('\n', at) + 1;
  CHECK(editor.select(at, at) && editor.insert_table_row());
  CHECK(page.verify(std::string(source).insert(next, "|   |   |\r\n")));
  CHECK(page.x("v0") > a && page.x("v0") < b && page.x("v3") < 0);
  CHECK(editor.undo() && page.verify(source) && close(page.x("v0"), b));
  CHECK(editor.remove_table_row());
  CHECK(page.verify(std::string(source).erase(begin, next - begin)));
  CHECK(page.x("v0") > b && close(page.x("v0"), page.x("v4")));
  CHECK(editor.undo() && page.verify(source) && close(page.x("v0"), b));

  // A rule-only edit must reposition previously measured body cells
  // without shaping the rule or measuring any unchanged cell again.
  CHECK(editor.set_table_alignment(markdown::TableAlignment::right));
  CHECK(page.verify(std::string(source).replace(source.find(":---"), 4, "---:"), 1, 0));
  CHECK(page.x("A0") > a && close(page.x("v0"), b));
  CHECK(editor.undo() && page.verify(source, 1, 0) && close(page.x("A0"), a));
  CHECK(!editor.can_undo());
  return true;
}
} // namespace

int main() { return reflow() ? 0 : 1; }
