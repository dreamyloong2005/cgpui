#include "cgpui/ui/grid_fragment_flow.hpp"
#include "grid_test_support.hpp"

#include <iostream>

namespace {
using namespace cgpui;

// A rounded offset plus a rounded breadth need not equal the next
// offset. The continuous allocation, not this difference, defines gaps.
void check(int extent, int count, bool reverse, bool span) {
  auto pattern = "repeat(" + std::to_string(count) + ",1fr)";
  auto css = reverse ? "grid:20px / " + pattern + ";direction:rtl" : "grid:" + pattern + " / 20px";
  GridElement root(parse_grid_template(css).value(),
      {.base={.preferred_size={static_cast<float>(extent),static_cast<float>(extent)}}});
  for (int i = 1; i <= count; ++i)
    root.children().push_back(div().row_start(reverse ? 1 : i).col_start(reverse ? i : 1).build());
  if (span) root.children().push_back(div().row_start(1).col_start(1)
      .row_span(reverse ? 1 : count).col_span(reverse ? count : 1).build());
  const auto flow = layout_grid_fragment_flow(root, {}, {static_cast<float>(extent), {}, GridFragmentainer::page, reverse});
  if (!flow) throw std::runtime_error(flow.error().message);
  const auto& tracks = reverse ? flow->continuous.columns : flow->continuous.rows;
  if (flow->page_count != 1 || flow->slices.size() != count + span ||
      static_cast<float>(flow->content_extent) != extent)
    throw std::runtime_error("rounding created an extra page");
  for (const auto& slice : flow->slices) {
    const auto id = slice.child_index;
    const auto bounds = root.children()[id]->layout_bounds().value();
    if (slice.offset != (id == count ? 0 : tracks.offsets[id]) ||
        (reverse ? slice.clip.size.width != bounds.size.width : slice.clip.size.height != bounds.size.height))
      throw std::runtime_error("fragment position drifted from the continuous track");
  }
}
} // namespace

int main() {
  int failures = 0;
  for (auto [extent, count] : {std::pair{100,12}, {211,6}, {256,7}, {120,9}})
    for (bool reverse : {false, true})
      for (bool span : {false, true}) {
        try { check(extent, count, reverse, span); }
        catch (const std::exception& e) {
          std::cerr << extent << "/" << count << " reverse=" << reverse << " span=" << span << ": " << e.what() << '\n';
          ++failures;
        }
      }
  return failures;
}
