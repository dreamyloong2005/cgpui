#include "cgpui/ui/grid_fragment_flow.hpp"
#include "grid_test_support.hpp"

#include <iostream>

namespace {
using namespace cgpui;

void zero_spans(bool middle, int gap) {
  const auto rows = middle ? "20px 0px 20px" : "0px 20px 0px";
  auto root = grid().grid_template(parse_grid_template(
      std::string("grid:") + rows + " / 20px 20px").value()).row_gap(gap)
      .child(div().row_span(3).col_start(1))
      .child(div().row_start(2).col_start(2).grid_breaks({.before=GridBreak::page, .after=GridBreak::page}))
      .build();
  const auto flow = layout_grid_fragment_flow(grid_test::grid_node(root), {}, {100});
  if (!flow) throw std::runtime_error(flow.error().message);
  if (flow->slices.size() != 4 || flow->page_count != 3 || flow->content_extent != (middle ? 220 : 200))
    throw std::runtime_error("zero track cancelled a forced span break");
  for (std::size_t i = 0; i < 3; ++i) {
    const auto& s = flow->slices.at(i+1);
    if (s.child_index || s.page_index != i || s.offset || s.forced_after != (i != 2) ||
        s.clip.origin.y != flow->continuous.rows.offsets[i] || s.clip.size.height != flow->continuous.rows.sizes[i])
      throw std::runtime_error("zero track promoted a gutter into spanning content");
  }
}

void check(bool nested, bool earlier, GridFragmentainer host) {
  // Only 20px before each parent cut. After 12px the next 46px child
  // track cannot break. Both forced boundaries still apply to siblings.
  auto subject = grid().grid_template(parse_grid_template("grid:12px 46px / 20px;row-gap:2px").value())
      .row_span(3).col_start(1);
  const GridBreaks request{.before=earlier ? GridBreak::force : GridBreak::automatic};
  subject = std::move(subject).child(div().row_start(1));
  if (nested) {
    subject = std::move(subject).child(grid().grid_template(parse_grid_template("grid:46px / 20px").value())
        .row_start(2).grid_breaks(request));
  } else {
    subject = std::move(subject).child(div().row_start(2).grid_breaks(request));
  }
  auto root = grid().grid_template(parse_grid_template("grid:repeat(3,20px) / 20px 20px").value())
      .child(std::move(subject))
      .child(div().row_start(2).col_start(2).grid_breaks({.before=GridBreak::column}))
      .child(div().row_start(3).col_start(2).grid_breaks({.before=GridBreak::column})).build();
  const auto result = layout_grid_fragment_flow(grid_test::grid_node(root), {}, {100,80,host});
  if (!result) throw std::runtime_error(result.error().message);
  const auto& s = result->slices;
  if (host == GridFragmentainer::page) {
    if (result->page_count != (earlier ? 2 : 1) || result->content_extent != 60 ||
        result->overflow_extent != (earlier ? 126 : 60))
      throw std::runtime_error("column deferrals affected page fragmentation");
    return;
  }
  if (result->page_count != 3 || result->content_extent != 200 || result->overflow_extent != 226 ||
      s.size() != 4 || s[0].child_index != 1 || s[0].page_index != 1 || s[0].offset ||
      s[1].child_index || s[1].page_index || s[1].offset != 20 || s[1].clip.size.height != 12 ||
      s[2].child_index || s[2].page_index != 2 || s[2].offset || s[2].clip.origin.y != 14 ||
      s[2].clip.size.height != 46 || s[3].child_index != 2 || s[3].page_index != 2 || s[3].offset ||
      s[2].descendants.size() != static_cast<unsigned>(nested))
    throw std::runtime_error("an intact continuation was cut, lost or resumed on the wrong page");
}
} // namespace

int main() {
  try {
    for (int gap : {3, 0})
      for (bool middle : {false, true}) zero_spans(middle, gap);
    for (bool nested : {false, true})
      for (bool earlier : {false, true})
        for (auto host : {GridFragmentainer::page, GridFragmentainer::column}) check(nested, earlier, host);
  } catch (const std::exception& e) {
    std::cerr << e.what() << '\n';
    return 1;
  }
}
