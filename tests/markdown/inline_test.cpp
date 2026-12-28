#include "cgpui/markdown/inline.hpp"

#include <iostream>
#include <string>
#include <string_view>

#define CHECK(...) do { if (!(__VA_ARGS__)) { std::cerr << __LINE__ << ": " #__VA_ARGS__ "\n"; return 1; } } while (false)

namespace {
using namespace cgpui::markdown;
using View = std::string_view;
using Spans = std::vector<InlineSpan>;

View text(View source, const InlineSpan& span) {
  return source.substr(span.begin, span.end - span.begin);
}

View url(View source, const InlineSpan& span) {
  return source.substr(span.url_begin, span.url_end - span.url_begin);
}

bool displays(View source, View expected) {
  auto boundary = [&](std::size_t p) {
    return p == source.size() || (p < source.size() && (source[p] & 0xc0) != 0x80);
  };
  std::string rendered;
  std::size_t previous = 0;
  for (const auto& span : parse_inline(source)) {
    if (previous > span.begin || span.begin >= span.end || !boundary(span.begin) || !boundary(span.end)) return false;
    if (span.image || span.link) {
      if (span.link == span.image || !span.label_begin || span.label_begin > span.begin ||
          source[span.label_begin - 1] != '[' || span.end + 2 > span.url_begin || span.url_begin >= span.url_end ||
          !boundary(span.url_begin) || !boundary(span.url_end)) return false;
    } else if (span.url_begin || span.url_end || span.label_begin) return false;
    previous = span.end;
    rendered += text(source, span);
  }
  return rendered == expected;
}
} // namespace

int main() {
  CHECK(parse_inline("").empty());
  CHECK(parse_inline("**bold**") == Spans{{.begin = 2, .end = 6, .bold = true}});
  CHECK(parse_inline("_a_") == Spans{{.begin = 1, .end = 2, .italic = true}});
  CHECK(parse_inline("~~x~~") == Spans{{.begin = 2, .end = 3, .strike = true}});
  CHECK(parse_inline("***b***") == Spans{{.begin = 3, .end = 4, .bold = true, .italic = true}});
  CHECK(displays("___abc___ *a* __b__ snake_case_name", "abc a b snake_case_name"));

  const View nested = "**a *b* ~~c~~ __d__ e**";
  const auto styles = parse_inline(nested);
  CHECK(displays(nested, "a b c d e") && styles.size() == 7);
  for (const auto& span : styles) CHECK(span.bold);
  CHECK(styles[1].italic && styles[3].strike && !styles.back().italic && !styles.back().strike);

  std::string utf8 = "中**👩‍💻**[مرحبا](../أ(ب).md)尾";
  const auto saved = utf8;
  const auto mapped = parse_inline(utf8);
  CHECK(utf8 == saved && displays(utf8, "中👩‍💻مرحبا尾") && mapped.size() == 4);
  CHECK(mapped[1].begin == 5 && mapped[1].bold && text(utf8, mapped[1]) == "👩‍💻");
  CHECK(mapped[2].link && !mapped[2].image && url(utf8, mapped[2]) == "../أ(ب).md");

  const View links = "*[a **b**](javascript:alert(1))*![替代](https://example.com/p.png)";
  const auto items = parse_inline(links);
  CHECK(displays(links, "a b替代") && items.size() == 3);
  CHECK(items[0].link && items[1].link && items[0].italic && items[1].italic && items[1].bold);
  CHECK(url(links, items[0]) == "javascript:alert(1)" && url(links, items[1]) == url(links, items[0]));
  CHECK(items[2].image && !items[2].link && !items[2].italic && url(links, items[2]) == "https://example.com/p.png");
  CHECK(items[0].label_begin == 2 && items[1].label_begin == 2 && items[2].label_begin == links.find("替代"));
  CHECK(displays(R"([a\]b](x\)y) \![label](x))", "a]b !label"));
  CHECK(displays("**[a*](uri) b**", "a* b"));

  const View code = "``a ` **b** [x](y)``";
  const auto literal = parse_inline(code);
  CHECK(literal.size() == 1 && literal.front().code && !literal.front().bold && !literal.front().link);
  CHECK(displays(code, "a ` **b** [x](y)"));
  CHECK(displays(R"(\*a\* \_ \` \[x](u) \\ \n)", R"(*a* _ ` [x](u) \ \n)"));
  CHECK(displays("[`]`](u)", "]"));
  CHECK(displays(R"(\``x`)", "`x"));

  for (View plain : {"<script>alert(1)</script>", "*unfinished", "a * b * c", "~~~x~~~",
                     "``x`", "[x](bad url)", "![img](a(b)", "[x]()", "[](u)", "尾\\"}) {
    CHECK(parse_inline(plain) == Spans{{.begin = 0, .end = plain.size()}});
  }
  std::string openers;
  for (int i = 0; i < 30000; ++i) openers += "[x](";
  openers.append(100000, '`');
  CHECK(parse_inline(openers) == Spans{{.begin = 0, .end = openers.size()}});
  return 0;
}
