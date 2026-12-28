#include "cgpui/ui/grid_fragment_flow.hpp"
#include "grid_test_support.hpp"

#include <algorithm>
#include <iostream>

namespace {
using namespace cgpui;
using grid_test::grid_node;

auto leaf() {
  return grid().grid_template(parse_grid_template("grid:15px 25px / 20px").value())
      .child(div().row_start(2).grid_breaks({.before=GridBreak::page}));
}

void check(const AnyElement& root, float limit, const char* reason) {
  const auto flow = layout_grid_fragment_flow(grid_node(root), {}, {100}).value();
  const auto& s = flow.slices;
  if (flow.continuous.rows.sizes.front() != 40 || s.size() != 3 || !s[0].forced_after ||
      s[1].page_index != 1 || s[1].clip.size.height != 25 || s[1].offset ||
      s[2].page_index != static_cast<std::size_t>(limit / 100) || s[2].offset != std::fmod(limit, 100.f) ||
      flow.page_count != 2 || flow.content_extent != limit + 10 || flow.overflow_extent != std::max(125.f, limit + 10))
    throw std::runtime_error(reason);
}

void nested() {
  const auto outer = [](auto child) {
    return grid().grid_template(parse_grid_template("grid:auto 10px / 20px").value())
        .child(std::move(child)).child(div().h(10)).build();
  };
  check(outer(leaf().h(40)), 40, "explicit height let item overflow grow the parent");
  check(outer(leaf().max_h(65)), 65, "max-height did not cap the automatic row");
  check(outer(leaf().max_h(115)), 115, "first-page blank space not charged against max-height");
  check(outer(leaf().max_h(150)), 125, "a loose maximum forced a larger box");
  check(outer(leaf().min_h(40).max_h(35)), 40, "maximum overrode the used minimum");
  check(outer(leaf().grid_placement(parse_grid_placement("max-height:55px").value())),
        55, "CSS item maximum ignored");
  check(outer(leaf().grid_placement(parse_grid_placement("height:40px").value())),
        40, "CSS item size ignored");
  check(outer(grid().grid_template(parse_grid_template("grid:auto / 20px").value())
      .max_h(80).child(leaf())), 80, "grandchild overflow escaped an intermediate cap");
}

void relayout() {
  const auto root = grid().grid_template(parse_grid_template("grid:auto 10px / 20px").value())
      .child(leaf()).child(div().h(10)).build();
  check(root, 125, "unconstrained child lost its automatic growth");
  auto& child = grid_node(root).children()[0];
  child->set_grid_placement(parse_grid_placement("max-height:65px").value());
  const auto flow = layout_grid_fragment_flow(grid_node(root), {}, {100, 60}).value();
  if (flow.content_extent != 75 || flow.overflow_extent != 85 ||
      flow.slices.back().page_index != 1 || flow.slices.back().offset != 5)
    throw std::runtime_error("partial page counted against the limit from page start instead of item start");
  child->set_grid_placement({});
  check(root, 125, "removing an item maximum left stale fragmentation limits");
}

void horizontal() {
  const auto root = grid().grid_template(parse_grid_template("grid:20px / auto 10px").value())
      .child(grid().grid_template(parse_grid_template("grid:20px / 15px 25px").value()).max_w(65)
          .child(div().col_start(2).grid_breaks({.before=GridBreak::page})))
      .child(div().w(10)).build();
  const auto flow = layout_grid_fragment_flow(grid_node(root), {}, {100, {}, GridFragmentainer::page, true}).value();
  if (flow.content_extent != 75 || flow.overflow_extent != 125 || flow.slices.back().offset != 65)
    throw std::runtime_error("fragment maximum did not follow the physical axis");
}
} // namespace

int main() {
  try {
    nested();
    relayout();
    horizontal();
  } catch (const std::exception& e) {
    std::cerr << e.what() << '\n';
    return 1;
  }
}
