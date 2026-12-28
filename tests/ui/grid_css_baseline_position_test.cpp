#include "cgpui/ui/grid_css.hpp"

#include <iostream>
#include <stdexcept>

namespace {
using namespace cgpui;

void canonical(const std::string& property, const std::string& input, const std::string& output) {
  const auto css = property + ": " + input;
  for (bool computed : {false, true}) {
    const auto value = grid_css_value(css, property, {}, computed);
    if (!value || *value != output)
      throw std::runtime_error("incorrect <baseline-position>: " + css);
  }
  if (grid_css_text(css).value() != property + ": " + output + ";")
    throw std::runtime_error("noncanonical <baseline-position>: " + css);
}

void longhands() {
  for (auto name : {"align-items", "justify-items", "align-self", "justify-self", "align-content"}) {
    canonical(name, "BASELINE first", "baseline");
    canonical(name, "baseline LaSt", "last baseline");
  }
  const auto item = parse_grid_placement(
      "align-content:baseline last;align-self:baseline first;justify-self:baseline last").value();
  if (item.content_baseline != GridContentBaseline::last || item.align_self != GridAlign::baseline ||
      item.justify_self != GridAlign::last_baseline ||
      parse_grid_placement(serialize_grid_css(item)).value().content_baseline != GridContentBaseline::last)
    throw std::runtime_error("item did not preserve the content baseline");
}

void shorthands() {
  for (auto name : {"place-items", "place-self"}) {
    canonical(name, "baseline last", "last baseline");
    canonical(name, "baseline last center", "last baseline center");
    canonical(name, "safe center baseline first", "safe center baseline");
    canonical(name, "baseline last baseline first", "last baseline baseline");
    canonical(name, "baseline first last baseline", "baseline last baseline");
    canonical(name, "baseline last baseline last", "last baseline");
    canonical(name, "baseline last baseline", "baseline last baseline");
  }
  // Preserve the canonical split of baseline | last baseline, not a
  // suffix on the first axis, when both splits match the grammar.
  const auto grid = parse_grid_template("place-items:baseline last baseline").value();
  const auto item = parse_grid_placement("place-self:baseline last baseline").value();
  if (grid.align_items != GridAlign::baseline || grid.justify_items != GridAlign::last_baseline ||
      item.align_self != GridAlign::baseline || item.justify_self != GridAlign::last_baseline)
    throw std::runtime_error("ambiguous alignment shorthand changed axes");
  canonical("place-items", "baseline last center legacy", "last baseline legacy center");
  canonical("place-content", "baseline last", "last baseline");
  canonical("place-content", "baseline first start", "baseline");
  canonical("place-content", "baseline last end", "last baseline end");
  const auto content = parse_grid_template("place-content:baseline last").value();
  if (content.align_content != GridDistribution::last_baseline ||
      content.justify_content != GridDistribution::start)
    throw std::runtime_error("omitted content alignment must default to start");
}

void invalid() {
  for (auto css : {"justify-content:baseline first", "place-content:baseline last baseline",
                   "place-content:center baseline last", "align-items:baseline last first",
                   "align-items:first baseline last", "justify-items:baseline legacy",
                   "place-items:baseline last first", "place-items:safe baseline last"})
    if (parse_grid_template(css) || grid_css_text(css)) throw std::runtime_error(css);
  for (auto css : {"align-self:baseline first last", "justify-self:baseline last baseline",
                   "align-content:baseline first last", "place-self:last baseline first",
                   "place-self:baseline first baseline last first"})
    if (parse_grid_placement(css) || grid_css_text(css)) throw std::runtime_error(css);
}
} // namespace

int main() {
  try {
    longhands();
    shorthands();
    invalid();
  } catch (const std::exception& e) {
    std::cerr << e.what() << '\n';
    return 1;
  }
}
