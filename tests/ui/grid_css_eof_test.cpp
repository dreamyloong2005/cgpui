#include "cgpui/ui/grid_css_variables.hpp"

#include <iostream>
#include <stdexcept>

namespace {
using namespace cgpui;

void columns(std::string_view input, std::string_view expected) {
  const std::string property = "grid-template-columns";
  const auto css = property + ": " + std::string(input);
  const auto typed = parse_grid_template(css);
  if (!typed || grid_css_value(css, property).value() != expected ||
      grid_css_value(css, property, {}, true).value() != expected ||
      grid_css_text(css).value() != property + ": " + std::string(expected) + ";" ||
      grid_css_value(serialize_grid_css(*typed), property).value() != expected)
    throw std::runtime_error("Grid CSS EOF recovery: " + css);
}

void recover() {
  // CSS Syntax §4.3: comments disappear, escaped EOF becomes U+FFFD.
  columns("1fr /*", "1fr");
  columns("1fr/* ) ]; grid-template-columns: 2fr", "1fr");
  const auto gap = parse_grid_template("grid: none; gap: 1px /*");
  if (!gap || gap->column_gap != 1 || gap->row_gap != 1)
    throw std::runtime_error("EOF comment swallowed a complete gap");
  const auto placement = parse_grid_placement("grid-column: foo\\");
  if (!placement || placement->column.start_name != "foo\uFFFD" ||
      grid_css_value("grid-column: foo\\", "grid-column").value() != "foo\uFFFD")
    throw std::runtime_error("escaped EOF in grid line name");

  // CSS Syntax §§5.5.9–10: EOF closes pending functions and simple blocks.
  columns("10px [a", "10px [a]");
  columns("repeat(2, 10px", "repeat(2, 10px)");
  columns("repeat(2, minmax(1px, 1fr /*", "repeat(2, minmax(1px, 1fr))");
  columns("repeat(2, 10px [a\\", "repeat(2, 10px [a\uFFFD])");
  columns("subgrid repeat(2, [x] [y", "subgrid repeat(2, [x] [y])");
  columns(R"(1fr [a\] b\()", R"(1fr [a\] b\(])");
  columns(R"(1fr [a\] b\(])", R"(1fr [a\] b\(])");
  const auto math = parse_grid_template("gap: calc((2px + 3px");
  if (!math || math->row_gap != 5)
    throw std::runtime_error("EOF did not close the nested math block");
}

void invalid() {
  for (const auto value : {"repeat(2, 1fr]", "repeat(2, 1fr [a)", "repeat(2, 1fr))",
                           "10px [a)", "1fr]", "repeat(2,", "minmax(1px", "1fr [span",
                           "repeat(2, 1fr; gap: 1px", "repeat(2, 1fr !important", "/*"}) {
    const auto css = std::string("grid-template-columns: ") + value;
    if (parse_grid_template(css) || grid_css_text(css))
      throw std::runtime_error("recovered invalid Grid input: " + css);
  }
}

void bindings() {
  const auto a = parse_grid_bound_template("grid-template-columns: repeat(2, var(--s", "--s:3px");
  const auto b = parse_grid_bound_template("grid-template-columns: var(--s); gap: 4px", "--s:3px /*");
  if (!a || a->column_repeats.size() != 1 || a->column_repeats[0].count != 2 ||
      !b || b->column_gap != 4 || b->columns.size() != 1 || b->columns[0].value != 3)
    throw std::runtime_error("EOF crossed the boundary of a numeric variable");
}
} // namespace

int main() {
  try {
    recover();
    invalid();
    bindings();
  } catch (const std::exception& e) {
    std::cerr << e.what() << '\n';
    return 1;
  }
}
