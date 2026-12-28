#include "../../src/markdown/preview_internal.hpp"

#include <algorithm>
#include <iostream>

#define CHECK(...) do { if (!(__VA_ARGS__)) { std::cerr << __LINE__ << ": " #__VA_ARGS__ "\n"; return 1; } } while (false)

namespace {
using cgpui::markdown::BlockKind;
using cgpui::markdown::detail::Preview;
using cgpui::markdown::detail::preview;
using View = std::string_view;

bool boundary(View s, std::size_t pos) {
  return pos == s.size() || (pos < s.size() && (s[pos] & 0xc0) != 0x80);
}

bool valid(View raw, const Preview& p) {
  if (p.bytes.size() != p.text.size() + 1 || !std::ranges::is_sorted(p.bytes)) return false;
  for (std::size_t pos = 0; pos < p.bytes.size(); ++pos) {
    if (boundary(p.text, pos) && !boundary(raw, p.bytes[pos])) return false;
  }
  std::size_t next = 0;
  for (const auto& run : p.runs) {
    if (run.byte_start != next || run.byte_end <= next || !boundary(p.text, run.byte_end) ||
        run.attributes.link_id) return false;
    next = run.byte_end;
  }
  return next == p.text.size();
}
} // namespace

int main() {
  using enum BlockKind;
  using enum cgpui::RichTextDecoration;
  cgpui::WorkbenchTheme theme;
  theme.accent.r = 0.7F;
  theme.text.r = 0.1F;
  theme.text_muted.r = 0.4F;
  theme.surface_alt.b = 0.6F;
  // Visible end of item includes hidden padding and closing syntax.
  for (const View raw : {"- ", "23) [x]  ", "* [ ] ", "> >  ", "- [a](url)", "> **b**"}) {
    const auto projected = preview(raw, raw.front() == '>' ? quote : list, true, true, theme);
    CHECK(valid(raw, projected) && projected.bytes.back() == raw.size());
  }

  struct Case { BlockKind kind; View source; View text; bool first = true; bool last = true; };
  const Case lines[] = {
      {blank, "", ""}, {blank, " \t", ""}, {heading, "###", ""},
      {heading, " # C#   ", "C#"}, {heading, "  ## *标题* ### ", "标题"},
      {heading, R"(# abc \###)", "abc ###"}, {heading, "# ###", ""},
      {paragraph, "plain <script>x</script>", "plain <script>x</script>"},
      {paragraph, "![a **b**](file:///a)![c](http://x)", "[img] a b[img] c"},
      {paragraph, "[x](javascript:alert(1))", "x"},
      {paragraph, R"(\*literal\* `**code**`)", "*literal* **code**"},
      {list, "- *a*", "• a"}, {list, "  + [ ] todo", "  ☐ todo"},
      {quote, "> >   2) [X] **湾**", "│ │   2) ☑ 湾"}, {quote, ">>- [x](u)", "│ │ • x"},
      {list, "* [X] **完成**", "☑ 完成"}, {list, "23) [x]  done", "23) ☑ done"},
      {list, "1. [x](u)", "1. x"}, {list, "- [x]x", "• [x]x"},
      {quote, "> > *quote*", "│ │ quote"}, {quote, ">مرحبا", "│ مرحبا"},
      {table, R"(| a \| b | **字** |)", "a | b │ 字", true, false},
      {table, ":---|---:", ":--- │ ---:", false},
      {table, "---|---", "--- │ ---", false, false},
      {table, "| [A](x) |  | B |", "A │  │ B", false},
      {table, "  | a\\|b | x\\\\| 字 |  ", "a|b │ x\\ │ 字", false},
      {table, "a |   |", "a │ ", false},
      {table, "|   | b", " │ b", false},
      {table, "| --- | - |", "--- │ -", false},
      {table, "| **x | y** |", "**x │ y**", false},
      {fence, "   ````cpp", "</> cpp", true, false},
      {fence, " *x* [y](u)  ", " *x* [y](u)  ", false, false},
      {fence, "~~~", "~~~", false, false}, {fence, " ````  ", " ````  ", false},
      {fence, "unclosed **not bold**", "unclosed **not bold**", false},
  };
  for (const auto& c : lines) {
    const auto p = preview(c.source, c.kind, c.first, c.last, theme);
    CHECK(valid(c.source, p) && p.text == c.text);
  }

  // Only the physical second row is an alignment rule. A later row
  // containing identical source must retain its literal punctuation.
  const View rule = ":---|---:";
  const auto alignment = preview(rule, table, false, false, theme, true);
  CHECK(valid(rule, alignment) && alignment.text == "─── │ ───");

  // Hit testing the only display boundary must type inside the pipes.
  // A leading, middle or trailing blank in a wider row needs one too.
  const View one = "|   |";
  const auto empty = preview(one, table, false, true, theme);
  CHECK(valid(one, empty) && empty.text.empty() && empty.bytes.front() == 2);
  CHECK(std::string(one).insert(empty.bytes.front(), "水") == "| 水  |");
  const View blanks = "|   |   |   |";
  const auto three = preview(blanks, table, false, true, theme);
  CHECK(valid(blanks, three) && three.text == " │  │ ");
  CHECK(three.bytes.front() == 2 && three.bytes[View(" │ ").size()] == 6 && three.bytes.back() == 10);
  CHECK(preview("||", table, false, true, theme).bytes.front() == 1);

  const View utf8 = "# **👩‍💻** & [中文](url) ###";
  const auto title = preview(utf8, heading, true, true, theme);
  CHECK(valid(utf8, title) && title.text == "👩‍💻 & 中文");
  CHECK(title.bytes.front() == 4 && title.bytes.back() == utf8.find(']'));
  CHECK(title.bytes[title.text.find("中文")] == utf8.find("中文"));
  CHECK(title.runs.front().attributes.foreground->r == theme.accent.r);
  CHECK(title.runs.front().attributes.font_weight == cgpui::font_weight_bold);
  CHECK(!title.runs.back().attributes.font_weight && !title.runs.back().attributes.font_style);
  CHECK(title.runs.back().attributes.decorations == underline);
  CHECK(title.heading_level == 1);
  const auto unfilled = preview("  ######  ###  ", heading, true, true, theme);
  CHECK(unfilled.heading_level == 6 && unfilled.text.empty() && unfilled.bytes.front() == 10);

  const View styles = "**A***"; // Unequal runs remain literal.
  CHECK(preview(styles, paragraph, true, true, theme).text == styles);
  const View raw = "**A** *B* [~~C~~](x) `D`";
  const auto rich = preview(raw, paragraph, true, true, theme);
  CHECK(valid(raw, rich) && rich.text == "A B C D" && rich.runs.size() == 7);
  CHECK(rich.runs[0].attributes.foreground->r == theme.accent.r);
  CHECK(rich.runs[0].attributes.font_weight == cgpui::font_weight_bold && !rich.runs[0].attributes.font_style);
  CHECK(rich.runs[2].attributes.font_style == cgpui::FontStyle::italic && !rich.runs[2].attributes.font_weight);
  CHECK(rich.runs[2].attributes.decorations == none);
  CHECK(rich.runs[4].attributes.decorations == (strikethrough | underline));
  CHECK(rich.runs[6].attributes.background->b == theme.surface_alt.b);
  CHECK(rich.bytes.back() == raw.size() - 1);

  const View label = "[***Wind***](port)";
  const auto linked = preview(label, paragraph, true, true, theme);
  CHECK(valid(label, linked) && linked.text == "Wind" && linked.runs.size() == 1);
  const auto& attributes = linked.runs.front().attributes;
  CHECK(attributes.font_style == cgpui::FontStyle::italic && attributes.font_weight == cgpui::font_weight_bold);
  CHECK(attributes.decorations == underline);

  const View alt = "a![**x**](image.png)";
  const auto image = preview(alt, paragraph, true, true, theme);
  CHECK(valid(alt, image) && image.text == "a[img] x");
  CHECK(image.bytes[1] == 1 && image.bytes[7] == alt.find('x') && image.bytes.back() == alt.find('x') + 1);
  return 0;
}
