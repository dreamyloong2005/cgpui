#include "cgpui/ui/grid_fragment_flow.hpp"
#include "grid_test_support.hpp"

#include <iostream>

namespace {
using namespace cgpui;
using B = GridBreak;

void peer(bool protect, bool empty_track) {
  const auto root = grid().w(50).grid_template(parse_grid_template(
      empty_track ? "grid-template-columns:0% 100%" : "grid-template-columns:40% 60%").value())
      .child(div().h(70).col_span(2))
      .child(div().grid_breaks({.before=B::avoid, .inside=protect ? B::avoid : B::automatic}))
      .child(div().child(div().h(30).flex_item({.inline_block=true}))
                  .child(div().h(70).flex_item({.inline_block=true}))).build();
  const auto flow = layout_grid_fragment_flow(grid_test::grid_node(root), {}, {100}).value();
  const auto& s = flow.slices;
  if (protect) {
    if (s.size() != 3 || s[1].page_index != 1 || s[2].page_index != 1 || flow.content_extent != 200)
      throw std::runtime_error("a protected peer broke instead of relaxing the outer avoid");
  } else if (s.size() != 5 || s[1].offset != 70 || s[1].clip.size.height != 30 ||
             s[2].page_index != 1 || s[3].offset != 70 || s[3].clip.size.height != 30 ||
             s[4].page_index != 1 || flow.content_extent != 170)
    throw std::runtime_error("a stretched empty peer blocked a class B opportunity");
}

void oversized(bool protect) {
  auto root = grid().w(25).child(div().h(150))
      .child(div().h(110).grid_breaks({.inside=protect ? B::avoid : B::automatic}))
      .child(div().grid_breaks({.before=B::avoid}).child(div().size(25,60).flex_item({.inline_block=true})))
      .build();
  const auto flow = layout_grid_fragment_flow(grid_test::grid_node(root), {}, {100}).value();
  const auto& s = flow.slices;
  if (flow.page_count != 4 || s.size() != 5 || s[2].page_index != (protect ? 2 : 1) ||
      s[2].offset != (protect ? 0 : 50) || s[3].clip.size.height != (protect ? 10 : 60) ||
      s[4].page_index != 3 || s[4].offset != (protect ? 10 : 0))
    throw std::runtime_error("a later avoided line overrode the preceding item's own break policy");
}
} // namespace

int main() {
  int failures = 0;
  for (bool protect : {true, false}) {
    try { peer(protect, true); peer(protect, false); }
    catch (const std::exception& e) { std::cerr << e.what() << '\n'; ++failures; }
    try { oversized(protect); }
    catch (const std::exception& e) { std::cerr << e.what() << '\n'; ++failures; }
  }
  return failures;
}
