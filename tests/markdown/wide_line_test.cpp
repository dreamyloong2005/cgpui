#include "cgpui/markdown/workspace.hpp"
#include "cgpui/renderer/text/text_shape_cache.hpp"
#include "cgpui/ui/paint.hpp"

#include <algorithm>
#include <chrono>
#include <iostream>
#include <string>

#define CHECK(...) do { if (!(__VA_ARGS__)) { std::cerr << __LINE__ << ": " #__VA_ARGS__ "\n"; return 1; } } while (false)

namespace {
using namespace cgpui;
using Clock = std::chrono::steady_clock;

struct Page {
  markdown::Workspace workspace;
  WorkbenchTheme theme = workbench_theme({.mode = SystemAppearanceMode::light});
  PaintList list;

  bool draw() {
    list.clear();
    if (!workspace.layout({{}, {1050, 280}}, {1}, theme)) return false;
    workspace.paint(list, theme);
    return true;
  }

  std::size_t longest() const {
    std::size_t bytes = 0;
    for (const auto& command : list.commands())
      if (command.kind == PaintCommandKind::text)
        bytes = std::max(bytes, command.text.content.size());
    return bytes;
  }
};

auto micros(Clock::time_point start, Clock::time_point end) {
  return std::chrono::duration_cast<std::chrono::microseconds>(end - start).count();
}
} // namespace

int main(int argc, char** argv) {
  Page page;
  auto& w = page.workspace;
  auto& e = w.editor();
  const auto& d = e.document();
  bool bounded = true;
  // Reverse order in a fresh process to distinguish first use from row
  // kind. A single-glyph draw can warm the fallback path independently.
  bool table_first = false;
  for (int i = 1; i < argc; ++i) {
    const std::string_view option = argv[i];
    if (option == "--table-first") table_first = true;
    else if (option == "--prime-cjk") {
      const auto start = Clock::now();
      CHECK(e.reset("海") && page.draw());
      std::cout << "wide.prime us=" << micros(start, Clock::now()) << std::endl;
    } else return 2;
  }
  for (const auto table : {table_first, !table_first}) {
    std::string input = table ? "A | B\n---|---\n| " : "- [x] ";
    input += std::string(32768, 'W') + "**END**";
    if (table) input += " | 42 |";
    CHECK(e.reset(input) && e.select(0, input.size()));
    const auto start = Clock::now();
    CHECK(page.draw());
    const auto cold = Clock::now();
    const auto bytes = page.longest();
    CHECK(page.draw() && !w.projected_lines());
    const auto idle = Clock::now();
    CHECK(e.select(input.size(), input.size()) && e.replace("海"));
    const auto splice = Clock::now();
    CHECK(page.draw() && d.source() == input + "海");
    const auto edit = Clock::now();
    std::cout << "wide.line table=" << table << " input=" << input.size() << " longest=" << bytes
              << " cold_us=" << micros(start, cold) << " idle_us=" << micros(cold, idle)
              << " splice_us=" << micros(idle, splice) << " edit_draw_us=" << micros(splice, edit) << std::endl;
    bounded &= bytes <= 3840 && page.longest() <= 3840;
    CHECK(e.history_bytes() == 3 && e.undo() && d.source() == input && e.anchor() == input.size());
  }
  CHECK(bounded);
  // Both panes select the full literal slice. Neither endpoint needs
  // another measurement during a static repaint, even on the reverse range.
  const std::string literal(9000, 'W');
  CHECK(e.reset(literal));
  for (auto at : {std::size_t{0}, literal.size()}) {
    CHECK(e.select(literal.size() - at, at) && page.draw());
    const auto lookups = text_shape_cache_statistics().lookup_count;
    CHECK(page.draw() && !w.projected_lines());
    // The two fill_text calls may still shape the two visible strings.
    CHECK(text_shape_cache_statistics().lookup_count - lookups <= 2);
  }
  const auto backend = default_text_shaping_backend();
  if (backend != TextShapingBackend::deterministic_fallback) {
    set_default_text_shaping_backend(TextShapingBackend::deterministic_fallback);
    CHECK(page.draw() && w.projected_lines() == 1);
    set_default_text_shaping_backend(backend);
    CHECK(page.draw() && w.projected_lines() == 1);
  }
  // A grapheme that fits but is larger than half of the window should
  // not disappear from *both* of its two legal caret positions.
  std::string combined = "e";
  for (int i = 0; i < 1000; ++i) combined += "\u0301";
  const std::string half(1920, 'w');
  CHECK(e.reset(half + combined + half));
  for (auto head : {half.size(), half.size() + combined.size()}) {
    CHECK(e.select(head, head) && page.draw());
    CHECK(std::ranges::count_if(page.list.commands(), [&](const auto& cmd) {
      return cmd.kind == PaintCommandKind::text && cmd.text.content.contains(combined);
    }) == 2);
  }
  const std::string big(24000, 'A');
  const auto head = "A | B\n---|---\n| one | 1 |\n";
  for (auto sizing : {markdown::TableSizing::full, markdown::TableSizing::adaptive}) {
    w.set_table_sizing(sizing);
    const auto table = head + ("| " + big + " | 2 |\n| three | 3 |");
    CHECK(e.reset(table) && page.draw() && w.measured_table_cells() == 6 && !w.source_window());
    const auto at = d.line_start(3) + 9000;
    CHECK(e.select(at, at) && page.draw() && w.projected_lines() == 1 && !w.measured_table_cells());
    const auto view = w.source_window();
    CHECK(view && view->begin > 0 && view->end - view->begin == 3840 && view->line_bytes == d.line(3).size());
    CHECK(e.move(1) && page.draw() && !w.projected_lines() && !w.measured_table_cells());
    CHECK(e.reset("A | B\n" + std::string(4200, '-') + "|---\n| ok | 2 |") && page.draw());
    CHECK(!w.measured_table_cells() && w.source_window() && page.longest() <= 3840);
    std::string tall = head;
    for (int i = 0; i < 12; ++i) tall += "| name | 42 |\n";
    CHECK(e.reset(tall + "| " + big + " | value |") && page.draw());
    CHECK(w.measured_table_cells() == 28 && !w.source_window());
  }
  CHECK(e.reset(std::string(3800, '>')) && page.draw() && w.source_window() && page.longest() == 3800);
  return 0;
}
