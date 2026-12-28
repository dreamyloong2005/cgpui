#include "cgpui/renderer/text/text_bidi_navigation.hpp"
#include "cgpui/renderer/text/text_visual_lines.hpp"

#include <iostream>
#include <string>
#include <string_view>

#define CHECK(...) do { if (!(__VA_ARGS__)) { std::cerr << __LINE__ << ": " #__VA_ARGS__ "\n"; return false; } } while (false)

namespace {
using namespace cgpui;
using enum TextCaretAffinity;

// Compare the topology with ordinary caret navigation on a single full
// measurement, not with navigation on a window that resets its endpoints.
bool compare(std::string_view text) {
  const auto nav = TextBidiNavigation::resolve(text);
  CHECK(nav);
  const auto m = measure_text(text, {}, 20);
  const auto n = m.grapheme_columns.size();
  CHECK(n);
  const auto byte = [&](std::size_t i) { return i == n ? text.size() : m.grapheme_columns[i].byte_start; };
  for (bool right : {false, true}) {
    auto at = nav->line_edge(!right);
    CHECK(at && at == text_visual_line_edge(m, 0, n, !right));
    std::size_t count = 0;
    while (at) {
      CHECK(++count <= 2 * n);
      const auto expected = text_visual_step(m, 0, n, *at, right);
      at = nav->step(*at, right);
      CHECK(at == expected);
    }
    CHECK(count >= n + 1);
    // Exercise the other affinity too, including clicks at logical ends.
    for (std::size_t i = 0; i <= n; ++i) {
      for (auto affinity : {downstream, upstream}) {
        const TextVisualCaret from{byte(i), affinity};
        CHECK(nav->step(from, right) == text_visual_step(m, 0, n, from, right));
      }
      for (auto j = i; j <= n; ++j)
        CHECK(nav->selection_edge(byte(i), byte(j), right) ==
              text_visual_selection_edge(m, 0, n, byte(i), byte(j), right));
    }
  }
  return true;
}

bool corpus() {
  constexpr std::string_view paragraphs[]{
      "אבג", "LאבR", "aאב12גדb", "A اب 1-2 ج", "אב (١٢) 3 ג  ",
      "א1-\u03081", "א(1)\u0483a", "e\u0301中𞤪ב\u05b0 12 ג", "א👩‍💻ב🇦🇧",
      "X\u2068\u2067א\u2069b\u2069Y", "a\u202eab12\u202cb", "א\t12\tב",
      // Coincident aliases of the same byte need not be consecutive.
      "A\u200f\u200f\u200f\u200fB", "A\u061c\u200e\u200f\u061cB",
      "א\u202b\u202d\u202c\u202cב", "\u2067\u2066\u2069\u2069א",
      "a\u2067ب\u2066x12\u2069ج\u2069z", "ab\u202e1\u202a12\u202c3\u202ccd"};
  for (auto text : paragraphs) {
    if (!compare(text)) {
      std::cerr << "paragraph: " << text << '\n';
      return false;
    }
  }
  return true;
}

bool bounds() {
  CHECK(!TextBidiNavigation::resolve({}));
  CHECK(!TextBidiNavigation::resolve("ASCII 12 中"));
  CHECK(!TextBidiNavigation::resolve("א\xff"));
  CHECK(!TextBidiNavigation::resolve("\xc0\x80א"));
  CHECK(!TextBidiNavigation::resolve("א\rב"));
  CHECK(!TextBidiNavigation::resolve("א\nב"));
  CHECK(!TextBidiNavigation::resolve("א\r\nב"));
  const auto nav = TextBidiNavigation::resolve("אe\u0301");
  CHECK(nav);
  CHECK(nav->contains(0) && nav->contains(2) && nav->contains(5));
  CHECK(!nav->contains(1) && !nav->contains(3) && !nav->contains(std::string_view::npos));
  for (bool right : {false, true}) {
    CHECK(!nav->step({1, downstream}, right)); // Inside Alef.
    CHECK(!nav->step({3, upstream}, right));   // Inside e + mark.
    CHECK(!nav->step({std::string_view::npos, upstream}, right));
    CHECK(!nav->step({2, static_cast<TextCaretAffinity>(2)}, right));
    CHECK(!nav->selection_edge(5, 2, right));
  }
  return true;
}

bool distant() {
  // A single rightward step between coincident stops covers almost
  // 64 KiB of source. The reverse walk uses the *other* pair of edges.
  constexpr std::size_t limit = 65536;
  constexpr auto last = limit - 1;
  std::string text{"L"};
  for (std::size_t i = 1; i < last; i += 2) text += "א";
  text += 'R';
  CHECK(text.size() == limit && TextBidiNavigation::max_paragraph_bytes == limit);
  const auto nav = TextBidiNavigation::resolve(text);
  CHECK(nav && !TextBidiNavigation::resolve(text + 'X'));
  text.assign(limit, 'x'); // The navigation index cannot borrow its input.
  CHECK(nav->line_edge(false) == TextVisualCaret{0, downstream});
  CHECK(nav->line_edge(true) == TextVisualCaret{limit, upstream});
  CHECK(nav->step({0, upstream}, true) == TextVisualCaret{1, upstream});
  CHECK(nav->step({1, upstream}, true) == TextVisualCaret{last, upstream});
  CHECK(nav->step({last, upstream}, true) == TextVisualCaret{last - 2, downstream});
  CHECK(nav->step({limit, downstream}, false) == TextVisualCaret{last, downstream});
  CHECK(nav->step({last, downstream}, false) == TextVisualCaret{1, downstream});
  CHECK(nav->step({1, downstream}, false) == TextVisualCaret{3, upstream});
  CHECK(nav->selection_edge(1, last, false) == TextVisualCaret{last, upstream});
  CHECK(nav->selection_edge(1, last, true) == TextVisualCaret{1, downstream});
  for (bool right : {false, true}) {
    auto at = nav->line_edge(!right);
    for (std::size_t i = 0; i < (limit - 2) / 2 + 4; ++i) {
      CHECK(at);
      at = nav->step(*at, right);
    }
    CHECK(at == nav->line_edge(right) && at && !nav->step(*at, right));
  }
  return true;
}

bool many_stops() {
  // Every adjacency has two distinct stops. The visual index, not
  // just the byte offset, must survive crossing 65535.
  std::string text;
  for (std::size_t i = 0; i < 21845; ++i) text += "xא";
  text += 'x';
  const auto nav = TextBidiNavigation::resolve(text);
  CHECK(nav && text.size() == 65536);
  auto at = nav->line_edge(false);
  for (std::size_t i = 0; i < 87382; ++i) {
    CHECK(at);
    const auto column = i / 2;
    const auto start = column / 2 * 3 + column % 2;
    const bool trailing = (column % 2) != (i % 2);
    const auto end = start + 1 + column % 2;
    CHECK(*at == TextVisualCaret{trailing ? end : start, trailing ? upstream : downstream});
    at = nav->step(*at, true);
  }
  CHECK(!at);
  return true;
}
} // namespace

int main() {
  cgpui::set_default_text_shaping_backend(cgpui::TextShapingBackend::deterministic_fallback);
  return corpus() && bounds() && distant() && many_stops() ? 0 : 1;
}
