#include "cgpui/ui/grid_css.hpp"

#include <iostream>

namespace {
using namespace cgpui;
int errors = 0;

void valid(std::string rule, std::string_view expected) {
  auto css = "grid:" + rule;
  const auto grid = parse_grid_template(css);
  const auto value = grid_css_value(css, "grid");
  if (grid && value && *value == expected) return;
  std::cerr << "expected " << expected << ", got " << (value ? *value : value.error().message) << '\n';
  ++errors;
}

void invalid(std::string rule) {
  auto css = "grid-template:" + rule;
  if (!parse_grid_template(css) && !grid_css_value(css, "grid-template")) return;
  std::cerr << "accepted " << rule << '\n';
  ++errors;
}

void repeat_counts() {
  // §7.2.3.1: both a track repeat and a subgrid name repeat take a
  // positive integer. CSS Values §5 saturates at the implementation limit.
  for (const std::string n : {"2147483648", "+2147483649", "10000000000000000000",
                              "1000000000000000000000000000000000000000000"}) {
    const auto rule = "subgrid repeat(" + n + ", [r]) / repeat(" + n + ", [c] 1px)";
    const auto expected = "subgrid repeat(2147483647, [r]) / repeat(2147483647, [c] 1px)";
    valid(rule, expected);
    const auto source = "grid-template:" + rule;
    const auto grid = parse_grid_template(source);
    if (!grid || grid->row_repeats.at(0).count != 2147483647 ||
        grid->column_repeats.at(0).count != 2147483647 ||
        grid_css_value(source, "grid-template", {}, true).value() != expected ||
        grid_css_value(serialize_grid_css(*grid), "grid-template").value() != expected) {
      std::cerr << "repeat count did not round-trip: " << n << '\n';
      ++errors;
    }
  }
  valid("repeat(2147483646, 1px) / none", "repeat(2147483646, 1px) / none");
  for (auto n : {"0", "-3000000000", "+2147483648.5", "2147483648e0"})
    invalid("repeat(" + std::string(n) + ", [a] 1px) / none");
  const std::string huge(64, '9');
  invalid("repeat(-" + huge + ", [a] 1px) / none");
  invalid("repeat(" + huge + "px, 1px) / none");
  invalid("repeat(1, " + huge + "px) / none");
  if (grid_css_value("order:-" + huge, "order").value() != "-2147483648" ||
      grid_css_value("order:+" + huge, "order").value() != "2147483647") {
    std::cerr << "large order saturation\n";
    ++errors;
  }
}
} // namespace

int main() {
  repeat_counts();
  for (auto value : {"[auto-flow] 1fr / [dense] 1fr", "[none] 1fr / [subgrid] auto",
                     "[dense] auto / auto-flow dense 20px", "auto-flow 20px / [auto-flow] 1fr",
                     R"([\/] 10px / [\]] 30px)", R"([x] "a" [left right] "b" [y] / [z] auto)"}) {
    valid(value, value);
  }
  valid(R"("a" [x] [y] "b")", R"("a" [x y] "b")");
  for (auto unit : {"\r\n", "\r", "\n", "\f"}) {
    valid(std::string("[\\31") + unit + "st] auto / 1fr", R"([\31 st] auto / 1fr)");
    valid(std::string("'a\\") + unit + "b'", R"("ab")");
  }
  for (auto value : {"[x] [y] 'a'", "'a' [x] [y]", "'a' [x] [y] / 1fr",
                     "'a' [x] [y] [z] 'b'", "[x] [y] 10px / 1fr", "'a' / 1fr [x] [y]"}) {
    invalid(value);
  }
  return errors ? 1 : 0;
}
