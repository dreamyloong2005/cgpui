#include "cgpui/markdown/editor.hpp"

#include <iostream>
#include <string>
#include <string_view>

#define CHECK(...) do { if (!(__VA_ARGS__)) { std::cerr << __LINE__ << ": " #__VA_ARGS__ "\n"; return false; } } while (false)

namespace {
using namespace cgpui::markdown;
using Text = std::string_view;

bool matches(const Document& doc, Text source) {
  Document fresh;
  CHECK(doc.parsed_blocks() == 1 && doc.source() == source && fresh.reset(source));
  CHECK(doc.line_count() == fresh.line_count() && doc.blocks().size() == fresh.blocks().size());
  for (std::size_t i = 0; i < doc.blocks().size(); ++i) {
    const auto a = doc.blocks()[i], b = fresh.blocks()[i];
    CHECK(a.kind == b.kind && a.begin == b.begin && a.end == b.end);
  }
  for (std::size_t i = 0; i < doc.line_count(); ++i)
    CHECK(doc.line_start(i) == fresh.line_start(i));
  return true;
}

bool replay(Text before, std::size_t from, std::size_t to, Text marker, Text after = {}) {
  Editor e;
  const auto& doc = e.document();
  CHECK(e.reset(before) && e.select(from, from) && e.select_table_range(to));
  const auto range = e.table_range();
  const auto cell = e.table_cell();
  CHECK(range && cell);
  // Keep an existing redo branch alive on every refusal.
  CHECK(e.replace("draft") && e.undo() && e.table_range() == range && e.table_cell() == cell);
  const auto revision = e.revision(), bytes = e.history_bytes();
  if (after.empty()) {
    CHECK(!e.toggle_marker(marker) && e.revision() == revision && e.history_bytes() == bytes);
    CHECK(doc.source() == before && e.table_cell() == cell && e.table_range() == range);
    CHECK(!e.can_undo() && e.redo());
    return true;
  }
  CHECK(e.toggle_marker(marker) && e.revision() == revision + 1 && !e.can_redo());
  CHECK(matches(doc, after) && e.table_range() == range &&
        e.table_cell() == TableCell{range->head_row, range->head_column, e.anchor(), e.head()});
  const auto history = e.history_bytes();
  CHECK(e.undo() && matches(doc, before) && e.table_range() == range && e.table_cell() == cell);
  CHECK(!e.can_undo() && e.redo() && matches(doc, after) && e.history_bytes() == history);
  return true;
}

bool edges() {
  constexpr Text rule = "\n---|---\n";
  const std::string prefix = "a|b\n---|---\n";
  const auto pair = [&](Text row, Text marker, Text result = {}) {
    const auto source = prefix + std::string(row);
    return replay(source, prefix.size(), source.size(), marker,
                  result.empty() ? std::string{} : prefix + std::string(result));
  };
  CHECK(pair("| |  |", "**"));
  CHECK(pair("plain|ends\\", "**")); // the last backslash escapes the new closer
  CHECK(pair("**# heading**|**x**", "**"));
  CHECK(pair("**ok**|**\u0301join**", "**")); // removal joins the pipe
  CHECK(pair("**ok**|**x\u200d**|", "**")); // removal captures the closing border
  CHECK(pair("**---**|__---__", "**", "---|---")); // still a body row
  CHECK(pair("|**# heading**|**x**|", "__", "|# heading|x|"));
  CHECK(pair("x\ty|__z__", "**", "**x\ty**|__z__")); // not a TSV round-trip
  CHECK(pair("[**a**](u)|**b** c", "**", "[**a**](u)|**b c**"));
  CHECK(pair("`*raw*`|[b](u)", "_", "_`*raw*`_|_[b](u)_"));
  CHECK(pair("x|y", "`"));
  CHECK(pair("x|y", "+++"));
  CHECK(replay("a|b\n**---**|**---**\n---|---", 4, 18, "**"));
  CHECK(pair("x|y\u200d", "**")); // a new closer must not join the text
  CHECK(replay("\u0301x|y\n---|---", 0, 4, "*"));
  CHECK(pair("**__x__**|**y**", "**", "x|y"));

  // Exactly 64 KiB per edited physical row, including unselected text.
  constexpr auto line = 64 * 1024;
  std::string pad(line - 6, 'z');
  CHECK(replay(prefix + "x|" + pad, prefix.size(), prefix.size(), "**", prefix + "**x**|" + pad));
  pad += 'z';
  CHECK(replay(prefix + "x|" + pad, prefix.size(), prefix.size(), "**"));
  CHECK(replay(prefix + "**x**|" + pad, prefix.size(), prefix.size(), "**"));

  // The intervening delimiter and final CRLF count towards the 1 MiB
  // rectangle budget, even though neither is parsed as a rich text cell.
  const std::string suffix = "x|y\r\n";
  std::string gap(rule);
  gap.insert(1, 1024 * 1024 - 3 - rule.size() - suffix.size() - 16, ' ');
  CHECK(replay("a|b" + gap + suffix, 0, 5 + gap.size(), "**", "**a**|**b**" + gap + "**x**|**y**\r\n"));
  gap.insert(1, " ");
  CHECK(replay("a|b" + gap + suffix, 0, 5 + gap.size(), "**"));

  std::string wide = "|", marked = "|", alignment = "|";
  for (int i = 0; i < 4096; ++i) {
    wide += "x|";
    marked += "~~x~~|";
    alignment += "---|";
  }
  CHECK(replay(wide + "\r" + alignment, wide.size() - 2, 1, "~~", marked + "\r" + alignment));
  std::string tail;
  for (int i = 0; i < 100'000; ++i) tail += "c|d\n";
  tail += "# next";
  CHECK(replay("# prev\n" + prefix + tail, 7, 9, "*", "# prev\n*a*|*b*\n---|---\n" + tail));
  return true;
}
} // namespace

int main() { return edges() ? 0 : 1; }
