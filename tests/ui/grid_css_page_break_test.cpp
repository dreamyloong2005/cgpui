#include "grid_test_support.hpp"

#include <iostream>

namespace {
using namespace cgpui;

void mapping(std::string suffix, std::string old_value, std::string new_value) {
  const auto modern = "break-" + suffix;
  const auto legacy = "page-" + modern;
  const auto shorthand = legacy + ": " + old_value;
  const auto longhand = modern + ": " + new_value;
  const auto placement = parse_grid_placement(shorthand);
  if (!placement || grid_css_text(shorthand).value() != longhand + ";" ||
      grid_css_value(shorthand, modern).value() != new_value ||
      grid_css_value(longhand, legacy).value() != old_value)
    throw std::runtime_error(shorthand + " did not map to " + longhand);
  if (old_value == "inherit" || old_value == "initial") return;
  const auto serialized = serialize_grid_css(*placement);
  if (grid_css_value(serialized, legacy, {}, true).value() != old_value ||
      grid_css_value(shorthand, modern, {}, true).value() != new_value)
    throw std::runtime_error("page break lost after serialization: " + serialized);
}

void invalid() {
  for (const auto suffix : {"before", "after", "inside"}) {
    const auto modern = std::string("break-") + suffix;
    const auto legacy = "page-" + modern;
    for (auto keyword : {"page", "column", "region", "avoid-page", "avoid-column", "avoid-region",
                         "recto", "verso", "always", "left", "right", "all"}) {
      const std::string v = keyword;
      const bool edge = modern != "break-inside";
      if (edge && (v == "always" || v == "left" || v == "right")) continue;
      if (parse_grid_placement(legacy + ":" + v) || grid_css_text(legacy + ":" + v))
        throw std::runtime_error(legacy + " accepted " + v);
      if (v == "page" || (!edge && !v.starts_with("avoid-"))) continue;
      if (!grid_css_value(modern + ":" + v, legacy).value().empty())
        throw std::runtime_error("legacy shorthand cannot represent " + v);
    }
  }
}

void cascade() {
  const auto css = "PAGE-break-before:ALWAYS!important;break-before:column;"
                   "break-after:right;page-break-after:avoid";
  const auto breaks = parse_grid_placement(css).value().breaks;
  if (breaks.before != GridBreak::page || breaks.after != GridBreak::avoid ||
      grid_css_text(css).value() != "break-before: page !important; break-after: avoid;" ||
      grid_css_value("page-break-after:always;break-after:column", "PAGE-BREAK-AFTER").value() != "")
    throw std::runtime_error("modern and legacy breaks did not share a cascade");
  const GridCssRule path[] = {{"page-break-after:always"}, {"break-after:inherit"}};
  if (grid_computed_value(path, "page-break-after").value() != "always" ||
      grid_computed_value(path, "break-after").value() != "page")
    throw std::runtime_error("inherited page break lost");

  auto root = grid().grid_template(parse_grid_template("grid:20px 20px / 20px").value())
      .child(div()).child(div().grid_placement(parse_grid_placement("page-break-before:always").value()))
      .build();
  const auto state = grid_test::grid_node(root).layout_grid({});
  if (state.fragments(100).value().size() != 2 ||
      state.fragments(100, 100, GridFragmentainer::column).value().size() != 1)
    throw std::runtime_error("legacy always must force a page break, not a column break");
}
} // namespace

int main() {
  try {
    for (auto name : {"before", "after", "inside"})
      for (auto v : {"auto", "avoid", "inherit", "initial"}) mapping(name, v, v);
    for (auto name : {"before", "after"}) {
      for (auto v : {"left", "right"}) mapping(name, v, v);
      mapping(name, "always", "page");
    }
    invalid();
    cascade();
  } catch (const std::exception& error) {
    std::cerr << error.what() << '\n';
    return 1;
  }
}
