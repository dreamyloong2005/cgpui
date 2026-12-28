#include "cgpui/ui/grid_fragment_flow.hpp"
#include "grid_test_support.hpp"

#include <iostream>

namespace {
using namespace cgpui;
using F = GridFragmentainer;

void check(float height, bool stretch, bool capped) {
  auto item = div().align_self(stretch ? GridAlign::stretch : GridAlign::start)
      .child(div().h(30)).child(div().h(50).grid_breaks({.before=GridBreak::column}));
  if (capped) item = std::move(item).max_h(height);
  const auto root = grid().grid_template(parse_grid_template("grid:auto / 25px 25px").value())
      .child(std::move(item)).child(div().h(height)).build();
  const auto flow = layout_grid_fragment_flow(grid_test::grid_node(root), {}, {100, {}, F::column}).value();
  const auto& fills = flow.background_fills;
  if (flow.continuous.rows.sizes.front() != height || flow.content_extent != height ||
      flow.overflow_extent != height || flow.page_count != 2 || flow.slices.size() != 4 ||
      flow.slices[0].clip.size.height != 30 || flow.slices[1].clip.size.height != 50 ||
      !flow.slices[0].forced_after || flow.slices[1].page_index != 1)
    throw std::runtime_error("continuous stretch space was consumed a second time after a break");
  if (fills.size() != (stretch && height > 150 ? 2 : 1) || fills[0].slice_index ||
      fills[0].page_index || fills[0].offset != 30 || fills[0].extent != 70)
    throw std::runtime_error("a taller peer suppressed the internal cut's background");
  if (fills.size() == 2 && (fills[1].slice_index != 1 || fills[1].page_index != 1 ||
      fills[1].offset != 50 || fills[1].extent != height - 150))
    throw std::runtime_error("unused stretch space must decorate only the final fragment");
  grid_test::expect(root, 0, {{0, 0}, {25, stretch ? height : 80.F}});
}
} // namespace

int main() {
  int failures = 0;
  for (auto height : {150.F, 170.F})
    for (bool stretch : {false, true})
      for (bool cap : {false, true}) {
        try { check(height, stretch, cap); }
        catch (const std::exception& e) {
          std::cerr << height << " stretch=" << stretch << " cap=" << cap << ": " << e.what() << '\n';
          ++failures;
        }
      }
  return failures;
}
