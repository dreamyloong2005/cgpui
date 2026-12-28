#include "../../src/markdown/line_window_internal.hpp"
#include "cgpui/markdown/editor.hpp"

#include <iostream>
#include <string>
#include <string_view>

#define CHECK(...) do { if (!(__VA_ARGS__)) { std::cerr << __LINE__ << ": " #__VA_ARGS__ "\n"; return false; } } while (false)

namespace {
using cgpui::markdown::Editor;
namespace md = cgpui::markdown::detail;
constexpr std::string_view mark = "\u070f", letter = "\u0860\u0732";

bool movement() {
  Editor e;
  // A Prepend binds to the right. Test the ASCII shortcuts in both
  // directions, including contiguous ASCII just beyond the cluster.
  for (std::string_view unit : {"\u070fA", "\u070f\u0860\u0732", "\u070f\u070f\u0712", "\u070f🇫🇷"}) {
    const auto text = std::string("ab").append(unit) + "cd";
    const auto end = 2 + unit.size();
    CHECK(e.reset(text) && e.move(1) && e.move(1) && e.head() == 2);
    CHECK(e.move(1, true) && e.anchor() == 2 && e.head() == end);
    for (std::size_t byte = 3; byte < end; ++byte)
      CHECK(!e.select(2, byte) && !e.select(byte, end));
    CHECK(e.anchor() == 2 && e.head() == end && e.move(-1, true) && e.head() == 2);
    CHECK(e.move(1) && e.move(1) && e.head() == end + 1);
    CHECK(e.move(-1) && e.head() == end && e.backspace() && e.document().source() == "abcd");
    CHECK(e.undo() && e.head() == end && e.move(-1) && e.head() == 2);
    CHECK(e.erase_forward() && e.document().source() == "abcd" && e.undo());
    CHECK(!e.find(mark) && !e.find_previous(unit.substr(mark.size())));
    CHECK(!e.replace_all(mark, "x") && e.can_redo() && e.document().source() == text);
    CHECK(e.find(unit) && e.anchor() == 2 && e.head() == end);
  }
  return true;
}

bool seam() {
  Editor e;
  constexpr std::string_view split = "\u070f\r\n\u0860\u0732!";
  constexpr std::string_view joined = "\u070f\u0860\u0732!";
  const auto end = mark.size() + letter.size();
  CHECK(e.reset(split) && e.move(1) && e.head() == 2);
  CHECK(e.move(1) && e.head() == 4 && e.move(-1, true) && e.head() == 2);
  CHECK(e.replace("") && e.document().source() == joined && e.head() == end && e.anchor() == end);
  CHECK(e.undo() && e.document().source() == split && e.anchor() == 4 && e.head() == 2);
  CHECK(e.redo() && e.head() == end && e.move(-1) && e.head() == 0);
  CHECK(e.reset("AB") && e.replace(mark) && e.head() == 3 && !e.select(2, 2));
  CHECK(e.undo() && e.head() == 0 && e.redo() && e.head() == 3);
  // The first asterisk is attached to the mark in the raw source. In
  // preview both asterisks disappear and the following letter joins it.
  constexpr std::string_view styled = "x\u070f**\u0860\u0732**y";
  const auto right = styled.find("**y");
  CHECK(e.reset(styled) && e.select(1, 1) && e.move_visible(1) && e.head() == right);
  CHECK(e.move_visible(-1) && e.head() == 1);
  CHECK(e.erase_visible(1) && e.document().source() == "xy" && e.head() == 1);
  CHECK(e.undo() && e.document().source() == styled && e.select(1, styled.find(letter)));
  CHECK(!e.replace_visible("z") && e.can_redo() && e.document().source() == styled);
  return true;
}

bool wide() {
  // Place the right and left window cuts exactly after the mark. Neither
  // may admit a partial cluster, even with a previously indexed crossing.
  const auto left = md::line_budget - mark.size();
  const auto right = md::line_budget + letter.size();
  const auto source = std::string(left, 'x').append(mark).append(letter) + std::string(2 * md::line_budget, 'z');
  md::Crossings seen;
  for (int i = 0; i < 2; ++i) {
    const auto before = md::line_window(source, 0, &seen);
    const auto after = md::line_window(source, md::line_budget * 3 / 2, &seen);
    CHECK(before.begin == 0 && before.end == left);
    CHECK(after.begin == right && after.end == right + md::line_budget);
    CHECK(!seen.empty() && seen.front().begin == left && seen.front().end == right);
  }
  // A run of prepends can exceed an entire window. Cold and warm reverse
  // jumps must both find the *first* prefix, never the last one.
  std::string long_run = "x";
  for (std::size_t i = 0; i < md::line_budget; ++i) long_run += mark;
  long_run += "Az";
  Editor e;
  const auto stop = long_run.size() - 1;
  CHECK(e.reset(long_run) && e.select(stop, stop));
  for (int i = 0; i < 2; ++i) {
    CHECK(!e.select(stop - 1, stop) && e.move(-1) && e.head() == 1);
    CHECK(e.move(1) && e.head() == stop);
  }
  return true;
}
} // namespace

int main() {
  return movement() && seam() && wide() ? 0 : 1;
}
