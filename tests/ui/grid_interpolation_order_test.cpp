#include "grid_test_support.hpp"

#include <iostream>

namespace {
using namespace cgpui;
using T = GridTrack;

void check(const GridTemplate& t, bool columns, std::string_view expected) {
  const auto property = columns ? "grid-template-columns" : "grid-template-rows";
  const auto text = grid_css_value(serialize_grid_css(t), property, {}, true).value();
  if (text != expected) throw std::runtime_error("expected " + std::string(expected) + ", got " + text);
}

void sections(bool columns) {
  auto from = GridTemplate::css();
  auto& tracks = columns ? from.columns : from.rows;
  tracks = {T::fit_content(20)};
  auto& groups = columns ? from.column_repeats : from.row_repeats;
  groups = {{.before = 1, .tracks = {T::minmax(T::px(10), T::fr())}, .count = 3},
            {.before = 0, .tracks = {T::px(4)}, .names = {{"x"}, {"y"}}, .count = 2},
            {.before = 0, .tracks = {T::px(8)}, .names = {{"s"}, {"t"}}, .count = 2}};
  const std::string property = columns ? "grid-template-columns:" : "grid-template-rows:";
  const auto to = parse_grid_template(property +
      "repeat(2,[a] 12px [b]) repeat(2,[c] 24px [d]) fit-content(60px) repeat(3,minmax(30px,3fr))").value();
  const auto ordered = parse_grid_template(serialize_grid_css(from)).value();
  const auto early = "repeat(2, [x] 6px [y]) repeat(2, [s] 12px [t]) fit-content(30px) repeat(3, minmax(15px, 1.5fr))";
  const auto late = "repeat(2, [a] 10px [b]) repeat(2, [c] 20px [d]) fit-content(50px) repeat(3, minmax(25px, 2.5fr))";
  for (const auto& a : {ordered, from}) {
    check(interpolate_grid(a, to, .25F), columns, early);
    check(interpolate_grid(to, a, .75F), columns, early);
    check(interpolate_grid(a, to, .5F), columns,
          "repeat(2, [a] 8px [b]) repeat(2, [c] 16px [d]) fit-content(40px) repeat(3, minmax(20px, 2fr))");
    check(interpolate_grid(a, to, .75F), columns, late);
    check(add_grid(a, to), columns,
          "repeat(2, [a] 16px [b]) repeat(2, [c] 32px [d]) fit-content(80px) repeat(3, minmax(40px, 4fr))");
  }
  if (groups.front().before != 1) throw std::runtime_error("animation reordered an input");
}

void used() {
  auto a = GridTemplate::css();
  a.rows = {T::px(6)};
  a.row_repeats = {{.before = 1, .tracks = {T::px(12)}, .count = 2},
                   {.before = 0, .tracks = {T::px(2)}, .count = 2}};
  a.row_names = {{}, {"inside"}, {}, {"suffix"}};
  const auto b = parse_grid_template("grid-template-rows:repeat(2, 6px) 14px repeat(2, 20px)").value();
  const auto mid = interpolate_grid(a, b, .25F);
  const auto actual = GridElement(mid).layout_grid({}).rows.resolved_css();
  if (actual != "3px [inside] 3px 8px [suffix] 14px 14px") throw std::runtime_error(actual);
  if (mid.row_repeats.front().before != 1 || mid.row_repeats.front().tracks.front().value != 14)
    throw std::runtime_error("interpolation changed endpoint storage order");
}
} // namespace

int main() {
  try {
    sections(false);
    sections(true);
    used();
  } catch (const std::exception& e) {
    std::cerr << e.what() << '\n';
    return 1;
  }
}
