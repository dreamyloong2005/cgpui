#include "cgpui/renderer/text/text_measurement.hpp"
#include "cgpui/ui/detail/text_grapheme.hpp"
#include "cgpui/ui/text_model.hpp"

#include <initializer_list>
#include <iostream>
#include <string>
#include <string_view>

#define CHECK(...) do { if (!(__VA_ARGS__)) { std::cerr << __LINE__ << ": " #__VA_ARGS__ "\n"; return false; } } while (false)

namespace {
using namespace cgpui;

bool check(std::initializer_list<std::string_view> clusters) {
  std::string text;
  for (auto cluster : clusters) text += cluster;
  TextModel model(text);
  model.set_selection(0, 0);
  const auto measured = measure_text(text);
  CHECK(measured.grapheme_columns.size() == clusters.size());
  std::size_t at = 0, index = 0;
  for (auto cluster : clusters) {
    const auto end = at + cluster.size();
    const auto& column = measured.grapheme_columns[index++];
    CHECK(column.byte_start == at && column.byte_end == end);
    CHECK(detail::next_grapheme_boundary(text, at) == end);
    for (auto cut = at + 1; cut < end; ++cut) CHECK(!detail::can_restart_grapheme(text, cut));
    CHECK(model.move_cursor_next() && model.cursor() == end);
    at = end;
  }
  for (auto it = clusters.end(); it != clusters.begin();) {
    at -= (--it)->size();
    CHECK(model.move_cursor_previous() && model.cursor() == at);
  }
  return true;
}

bool boundaries() {
  CHECK(check({"x", "\u070f\u0860\u0732", "y", "\u070f\u070fA", "B", "\u070f"}));
  CHECK(check({"\u070f", "\r\n", "\u070f", "\u2067", "\u070f", "\t", "\u070f", "\u200b"}));
  CHECK(check({"\u070f🇦🇧", "🇨", "\u070f👩\u200d💻", "!", "\u070f\u200dx", "y"}));
  CHECK(check({"\u06dd1", "\u06052", "\u08903", "\u08e2B", "\u0d4eA",
               "\U000110bdX", "\U00011a89Y", "\U00011f02Z"}));
  CHECK(check({"\u070e", "A", "\u0710", "B", "\U00011a8a", "C"}));
  CHECK(!detail::is_combining_mark(0x070f));
  CHECK(detail::can_restart_grapheme("A\u070fB", 1));
  TextModel seam("a\u0860\u0732b");
  seam.set_selection(1, 1);
  seam.insert_text("\u070f");
  CHECK(seam.cursor() == 8);
  CHECK(seam.backspace() && seam.text() == "ab" && seam.cursor() == 1);
  return true;
}
} // namespace

int main() {
  for (auto backend : {TextShapingBackend::deterministic_fallback, TextShapingBackend::native}) {
    set_default_text_shaping_backend(backend);
    if (!boundaries()) return 1;
  }
  return 0;
}
