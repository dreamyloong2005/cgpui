#include "wayland_surrounding_internal.hpp"
#include "cgpui/core/utf8.hpp"

#include <algorithm>
#include <iostream>
#include <limits>
#include <string>

#define CHECK(...) do { if (!(__VA_ARGS__)) { std::cerr << __LINE__ << ": " #__VA_ARGS__ "\n"; return 1; } } while (false)

int main() {
  using cgpui::wayland_surrounding;
  const auto empty = [](const cgpui::WaylandSurrounding& s) {
    return s.text.empty() && !s.cursor && !s.anchor;
  };
  const auto short_text = wayland_surrounding("click海", 8, 5);
  CHECK(short_text.text == "click海" && short_text.cursor == 8 && short_text.anchor == 5);
  const std::string separated = std::string("hi") + '\0' + "海" + '\0' + "abc";
  const auto middle = wayland_surrounding(separated, 3, 6);
  CHECK(middle.text == "海" && middle.cursor == 0 && middle.anchor == 3);
  CHECK(wayland_surrounding(separated, 2, 0).text == "hi");
  CHECK(wayland_surrounding(separated, 10, 10).text == "abc");
  CHECK(empty(wayland_surrounding(separated, 2, 3)));
  CHECK(empty(wayland_surrounding(separated, 10, 3)));
  CHECK(empty(wayland_surrounding("海", 2, 3)));
  CHECK(empty(wayland_surrounding("海", 0, 1)));
  CHECK(empty(wayland_surrounding("a\xff", 0, 0)));
  CHECK(empty(wayland_surrounding("", 1, 0)));
  CHECK(empty(wayland_surrounding("x", 0, std::numeric_limits<std::size_t>::max())));

  const std::string long_text(8193, 'x');
  const auto all = wayland_surrounding(long_text, 6100, 2100);
  CHECK(all.text.size() == 4000 && all.anchor == 0 && all.cursor == 4000);
  CHECK(empty(wayland_surrounding(long_text, 2100, 6101)));
  CHECK(wayland_surrounding(long_text, 0, 2).text.size() == 4000);
  const auto tail = wayland_surrounding(long_text, long_text.size(), long_text.size() - 1);
  CHECK(tail.text.size() == 4000 && tail.cursor == 4000 && tail.anchor == 3999);

  std::string mixed;
  for (int i = 0; i < 1000; ++i) mixed += "🐾a海";
  for (std::size_t start = 0; start <= 7800; start += 8) {
    const auto end = start + 5;
    const auto s = wayland_surrounding(mixed, start, end);
    CHECK(s.text.size() >= 3994 && s.text.size() <= 4000 && cgpui::utf8::valid(s.text));
    CHECK(s.cursor >= 0 && s.anchor == s.cursor + 5 && static_cast<std::size_t>(s.anchor) <= s.text.size());
    CHECK(static_cast<std::size_t>(s.cursor) <= start && mixed.substr(start - s.cursor, s.text.size()) == s.text);
    const auto reverse = wayland_surrounding(mixed, end, start);
    CHECK(reverse.text == s.text && reverse.anchor == s.cursor && reverse.cursor == s.anchor);
  }
  return 0;
}
