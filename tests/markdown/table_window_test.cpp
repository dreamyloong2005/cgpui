#include "cgpui/markdown/workspace.hpp"
#include "cgpui/ui/paint.hpp"

#include <cmath>
#include <cstddef>
#include <iostream>
#include <string>
#include <string_view>

#define CHECK(...) do { if (!(__VA_ARGS__)) { std::cerr << __LINE__ << ": " #__VA_ARGS__ "\n"; return 1; } } while (false)

namespace {
using namespace cgpui;
constexpr auto header = "| A | B | C |\r\n| :--- | --- | --- |\r\n";
constexpr auto body = "| x | y | z |\n";

struct Page {
  markdown::Workspace workspace;
  WorkbenchTheme theme = workbench_theme({.mode = SystemAppearanceMode::light});
  PaintList list;

  bool show(std::size_t line, float scale = 1) {
    auto& editor = workspace.editor();
    const auto at = editor.document().line_start(line);
    list.clear();
    list.set_scale({scale});
    if (!editor.select(at, at) || !workspace.layout({{}, {1536, 200}}, {scale}, theme)) return false;
    workspace.paint(list, theme);
    return line >= workspace.first_line() && line < workspace.first_line() + workspace.visible_lines();
  }

  // Compare logical column origins, not glyph widths or a particular font.
  float x(std::string_view content) const {
    for (const auto& command : list.commands())
      if (command.kind == PaintCommandKind::text && command.text.bounds.origin.x >= 768 &&
          command.text.content == content) return command.text.bounds.origin.x;
    return -1;
  }
};

bool same(float a, float b) { return a >= 0 && b >= 0 && std::abs(a - b) < 0.05F; }
} // namespace

int main() {
  Page page;
  auto& w = page.workspace;
  auto& e = w.editor();
  std::string source = header;
  for (int i = 2; i < 9999; ++i)
    source += i == 5000 ? "| Wide station in the middle | m | n |\n" : body;
  source += "| u | Very wide station at the end | tail | extra |";
  CHECK(e.reset(source) && e.document().line_count() == 10000 && e.document().blocks().size() == 1);
  CHECK(page.show(0) && w.measured_table_cells() == 29998);
  const auto full_second = page.x("B"), full_third = page.x("C");
  std::cout << "table.window full=" << w.measured_table_cells() << '\n';
  w.set_table_sizing(markdown::TableSizing::adaptive);
  CHECK(page.show(0) && !w.first_line());
  const auto rows = w.visible_lines(), cold = w.measured_table_cells();
  std::cout << "table.window lines=10000 visible=" << rows << " cold=" << cold << std::endl;
  CHECK(rows > 2 && rows < 100 && cold == (rows - 1) * 3);
  const auto base = page.x("B"), base_third = page.x("C");
  CHECK(same(base, page.x("y")) && same(base_third, page.x("z")));
  CHECK(page.show(0) && !w.projected_lines() && !w.measured_table_cells());
  std::cout << "table.window idle=" << w.measured_table_cells() << '\n';

  // No overlap, then a one-row scroll. The new maximum must move cells
  // in already projected rows in the very same layout.
  CHECK(page.show(4999) && w.measured_table_cells() == rows * 3 && same(page.x("y"), base));
  CHECK(page.show(5000) && w.projected_lines() == 1 && w.measured_table_cells() == 3);
  const auto middle = page.x("m"), third = page.x("n");
  CHECK(middle > base && same(middle, page.x("y")) && same(third, page.x("z")));

  // A ragged body row adds a new column. Existing maxima for other
  // columns survive a jump even when no rows are shared between pages.
  CHECK(page.show(9999) && w.measured_table_cells() == rows * 3 + 1);
  const auto last = page.x("tail");
  CHECK(same(page.x("Very wide station at the end"), middle));
  CHECK(last > third && same(last, page.x("z")) && page.x("extra") > last);
  CHECK(page.show(9999) && !w.measured_table_cells());
  CHECK(page.show(0) && w.measured_table_cells() == cold);
  CHECK(same(page.x("B"), middle) && same(page.x("C"), last));
  CHECK(same(full_second, middle) && same(full_third, last));
  w.set_table_sizing(markdown::TableSizing::adaptive);
  CHECK(page.show(0) && !w.measured_table_cells());
  w.set_table_sizing(markdown::TableSizing::full);
  CHECK(page.show(0) && w.measured_table_cells() == 29998 && same(page.x("C"), last));
  w.set_table_sizing(markdown::TableSizing::adaptive);
  CHECK(page.show(0) && w.measured_table_cells() == cold);
  CHECK(page.show(5000) && same(page.x("m"), middle));
  CHECK(page.show(0) && same(page.x("B"), middle));

  // An edit even on a hidden line must discard offscreen maxima. Keep
  // only the unchanged page's measurements, including across undo.
  CHECK(e.find("Wide station in the middle") && e.replace("f") && page.show(0));
  CHECK(!w.projected_lines() && !w.measured_table_cells() && same(page.x("B"), base));
  CHECK(e.undo() && page.show(0) && same(page.x("B"), base));
  CHECK(!w.projected_lines() && !w.measured_table_cells());
  CHECK(page.show(5000) && same(page.x("m"), middle));
  CHECK(page.show(0, 2) && w.measured_table_cells() == cold && same(page.x("B"), page.x("y")));
  CHECK(page.x("B") < middle);
  CHECK(page.show(9999, 1) && w.measured_table_cells() == rows * 3 + 1 + 3); // Cold + hidden header.
  CHECK(page.show(0) && page.x("C") > base_third);
  CHECK(e.reset(source) && page.show(0) && w.measured_table_cells() == cold);
  CHECK(same(page.x("B"), base) && same(page.x("C"), base_third));

  // The line and byte limits apply independently. The 128th physical
  // line still fits the small-table policy; one more turns on windowing.
  std::string small = header;
  for (int i = 2; i < 127; ++i) small += body;
  small += "| Wide station in the middle | m | n |";
  CHECK(e.reset(small) && page.show(0) && w.measured_table_cells() == 127 * 3);
  CHECK(same(page.x("B"), middle));
  CHECK(e.reset(small + "\n| x | y | z |") && page.show(0) && w.measured_table_cells() == cold);
  CHECK(same(page.x("B"), base));
  std::string short_table = header;
  for (std::size_t i = 0; i < rows; ++i) short_table += body;
  short_table += "| " + std::string(65536, 'W') + " | m | n |";
  CHECK(e.reset(short_table) && page.show(0) && w.measured_table_cells() == cold);
  CHECK(same(page.x("B"), base));

  // A whole page of literal windows is still inside this table. It must
  // not draw cells, or forget the wider column we already measured.
  std::string wide_page = header;
  for (std::size_t i = 0; i < rows; ++i) wide_page += body;
  const auto wide_at = 2 + rows;
  wide_page += "| Wide station in the middle | m | n |\n";
  for (std::size_t i = 0; i < rows + 1; ++i)
    wide_page += "| " + std::string(4000, 'W') + " | hidden | body |\n";
  for (int i = 0; i < 150; ++i) wide_page += body;
  CHECK(e.reset(wide_page) && page.show(0) && same(page.x("B"), base));
  CHECK(page.show(wide_at) && same(page.x("m"), middle));
  CHECK(page.show(wide_at + rows) && w.source_window() && !w.measured_table_cells());
  CHECK(page.x("hidden") < 0 && page.show(wide_at + rows + 1) && !w.measured_table_cells());
  CHECK(page.show(0) && same(page.x("B"), middle));

  // Huge headers by bytes or field count are not extra work on a cold
  // jump. Body rows here deliberately have only three fields.
  for (const auto wide : {false, true}) {
    std::string names, rules;
    for (int i = 0; i < (wide ? 129 : 3); ++i) {
      names += "| A ";
      rules += "| --- ";
    }
    if (!wide) names += std::string(4096, 'W');
    std::string table = names + "|\n" + rules + "|\n";
    for (int i = 2; i < 200; ++i) table += body;
    CHECK(e.reset(table) && page.show(199) && w.first_line() > 1);
    CHECK(w.measured_table_cells() == rows * 3 && same(page.x("y"), base));
  }
  return 0;
}
