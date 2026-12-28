#include "grid_test_support.hpp"

#include <iostream>

namespace {
using namespace cgpui;
using Names = std::vector<std::string>;
constexpr int limit = 9999;
int failed = 0;

// Grid §5.4 drops *lines* outside the limit. The final retained line
// still has both sides of a repeat boundary (§7.2.3.1).
void repeat(bool columns, std::string_view list, const Names& expected, float available = 0) {
  const auto property = columns ? "grid-template-columns:" : "grid-template-rows:";
  const auto spec = parse_grid_template(property + std::string(list)).value();
  GridElement box(spec, {.base = {.preferred_size = {available, available}}});
  const auto result = box.layout_grid({});
  const auto& axis = columns ? result.columns : result.rows;
  if (axis.explicit_count == limit && axis.names.size() == limit + 1 &&
      axis.names.back() == expected) return;
  std::cerr << property << list << " => line " << axis.names.size() << ":";
  if (!axis.names.empty()) for (const auto& name : axis.names.back()) std::cerr << " " << name;
  std::cerr << '\n';
  ++failed;
}

void area(bool columns) {
  // One rectangle crosses the limit. Another lies wholly past it,
  // with a valid name on the other axis. Check the full authored
  // string list *before* dropping tracks and use only bounded geometry.
  std::string cells;
  for (int i = 0; i < limit - 2; ++i) cells += columns ? ". " : "'.' ";
  const auto text = columns ? "'" + cells + "wide wide wide tail'" :
                              cells + "'wide' 'wide' 'wide' 'tail'";
  const auto css = "grid-template-areas:" + text + ";grid-auto-columns:1px;grid-auto-rows:1px";
  const auto spec = parse_grid_template(css);
  if (!spec) throw std::runtime_error("overlarge area: " + spec.error().message);
  if (grid_css_value(css, "grid-template-areas", {}, true).value().find("tail") == std::string::npos)
    throw std::runtime_error("computed area list was clipped at the layout limit");
  auto root = grid().grid_template(*spec)
      .child(div().grid_placement(parse_grid_placement("grid-area:wide").value()))
      .child(div().grid_placement(parse_grid_placement("grid-area:tail").value())).build();
  const auto state = grid_test::grid_node(root).layout_grid({});
  const auto& axis = columns ? state.columns : state.rows;
  if (axis.explicit_count != limit || axis.sizes.size() != limit)
    throw std::runtime_error("area escaped the track bound");
  grid_test::expect(root, 0, columns ? Rect{{9997, 0}, {2, 1}} : Rect{{0, 9997}, {1, 2}});
  grid_test::expect(root, 1, columns ? Rect{{9998, 0}, {1, 1}} : Rect{{0, 9998}, {1, 1}});
  auto invalid = spec->areas;
  if (columns) invalid.front() += " wide";
  else invalid.emplace_back("wide");
  if (valid_grid_areas(invalid))
    throw std::runtime_error("non-rectangular tail passed validation");
}

void auto_count(bool columns) {
  const auto css = std::string(columns ? "grid-template-columns:" : "grid-template-rows:") +
      "repeat(auto-fill, 4px) [mark] repeat(15000, 1px)";
  auto spec = parse_grid_template(css).value();
  const auto check = [&](const GridTemplate& t) {
    GridElement box(t, {.base = {.preferred_size = {15008, 15008}}});
    const auto result = box.layout_grid({});
    const auto& axis = columns ? result.columns : result.rows;
    if (axis.explicit_count != limit || axis.names.at(2) != Names{"mark"} ||
        axis.sizes.at(1) != 4 || axis.sizes.at(2) != 1)
      throw std::runtime_error("repeat count ignored a suffix beyond the track bound");
  };
  check(spec);
  auto& groups = columns ? spec.column_repeats : spec.row_repeats;
  groups.pop_back();
  (columns ? spec.columns : spec.rows).push_back(GridTrack::repeat(15000, GridTrack::px(1)));
  check(spec);
}

} // namespace

int main() {
  for (bool columns : {true, false}) {
    try {
      repeat(columns, "repeat(9999, [a] 1px [b]) [end]", {"b", "end"});
      repeat(columns, "repeat(9999, [a] 1px [b]) [end] 1px [lost]", {"b", "end"});
      repeat(columns, "repeat(9999, [a] 1px [b]) [end] repeat(2, [c] 1px) [lost]", {"b", "end", "c"});
      repeat(columns, "repeat(10000, [a] 1px [b]) [lost]", {"b", "a"});
      repeat(columns, "repeat(2147483647, [a] 1px [m] 1px [b]) [lost]", {"m"});
      repeat(columns, "repeat(auto-fill, [a] 1px [b]) [lost]", {"b", "a"}, 12000);
      repeat(columns, "repeat(auto-fill, [a] 1px [b]) [end]", {"b", "end"}, 9999);
      repeat(columns, "repeat(auto-fit, [a] 1px [b]) [lost]", {"b", "a"}, 10000);
      auto_count(columns);
      area(columns);
    } catch (const std::exception& e) {
      std::cerr << e.what() << '\n';
      ++failed;
    }
  }
  return failed != 0;
}
