#include "grid_test_support.hpp"

#include <iostream>

namespace {
using namespace cgpui;
int failures = 0;

void check(std::string_view css, std::string_view property, std::string_view expected,
           bool computed = false) {
  const auto value = grid_css_value(css, property, {}, computed);
  if (value && *value == expected) return;
  std::cerr << css << " -> " << property << ": expected " << expected << ", got "
            << (value ? *value : value.error().message) << '\n';
  ++failures;
}

void names() {
  // §§8.3–8.4: an occurrence-qualified name is NOT a bare name, so
  // omitted longhands default to auto even at the integer range limit.
  const auto css = R"(grid-area:\31 st +2147483648 / East -2147483649 / \31 st 9999999999 span)";
  const auto area = R"(2147483647 \31 st / -2147483648 East / span 2147483647 \31 st)";
  check(css, "grid-area", area);
  check(css, "grid-area", area, true);
  check(css, "grid-column-end", "auto", true);
  const auto p = parse_grid_placement(css);
  if (p) {
    check(serialize_grid_css(*p), "grid-area", area, true);
    check(grid_css_text(css).value(), "grid-area", area);
  } else ++failures;
  const GridCssRule path[]{{css}, {"grid-area:inherit;grid-column-start:East"}};
  const auto value = grid_computed_value(path, "grid-column");
  if (!value || *value != "East / auto") {
    std::cerr << "grid-column inherited the wrong default end\n";
    ++failures;
  }
  check("grid-area:2147483646 / -2147483647", "grid-area", "2147483646 / -2147483647");
}

void grammar() {
  // Exponent tokens are <number>, not <integer>. Inside calc() the
  // top-level result instead converts to the supported integer range.
  check("grid-row:calc(1e100)", "grid-row", "2147483647", true);
  check("grid-column:calc(-1e100)", "grid-column", "-2147483648", true);
  check("grid-column:span calc(-1e100) east", "grid-column", "span east", true);
  check("grid-column:calc(1e-100 + 2) east", "grid-column", "2 east", true);
  for (auto value : {"1e100", "-1e100", "span -2147483649", "2147483649.5", "0 east",
                     "east span 2147483648", "2147483648 span east", "span 2147483648 auto"}) {
    const auto css = std::string("grid-row:") + value;
    if (parse_grid_placement(css) || grid_css_text(css)) {
      std::cerr << "invalid line accepted: " << value << '\n';
      ++failures;
    }
  }
}

void layout() {
  // Clamp positions only after resolving named lines and spans. Both
  // items lie wholly outside the supported interval (§5.4).
  const auto a = parse_grid_placement("grid-column:missing -9999999999 / span 3");
  const auto b = parse_grid_placement("grid-column:span 2 / missing 9999999999");
  if (!a || !b) {
    ++failures;
    return;
  }
  auto root = grid().css_grid().grid_auto_cols({GridTrack::px(1)}).grid_rows({GridTrack::px(4)})
      .child(div().grid_placement(*a).row_start(1))
      .child(div().grid_placement(*b).row_start(1)).build();
  (void)root->layout({});
  grid_test::expect(root, 0, {{0, 0}, {1, 4}});
  grid_test::expect(root, 1, {{19997, 0}, {1, 4}});
}
} // namespace

int main() {
  try {
    names();
    grammar();
    layout();
    return failures ? 1 : 0;
  } catch (const std::exception& e) {
    std::cerr << e.what() << '\n';
    return 1;
  }
}
