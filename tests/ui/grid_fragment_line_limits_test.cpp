#include "cgpui/ui/grid_fragment_flow.hpp"
#include "grid_test_support.hpp"

#include <iostream>

namespace {
using namespace cgpui;

auto lines(std::initializer_list<float> heights) {
  auto item = div();
  for (auto height : heights)
    item = std::move(item).child(div().size(25,height).flex_item({.inline_block=true}));
  return item;
}

GridFragmentFlow columns(const AnyElement& root, float height = 100) {
  const auto result = layout_grid_fragment_flow(grid_test::grid_node(root), {},
                                               {height, {}, GridFragmentainer::column});
  if (!result) throw std::runtime_error(result.error().message);
  return *result;
}

void inheritance() {
  for (bool override : {false, true}) {
    auto item = lines({20,20,20,20,20});
    if (override) item = std::move(item).grid_breaks({.widows=1});
    auto root = grid().w(25).grid_breaks({.widows=3})
        .child(grid().child(std::move(item))).build();
    const auto f = columns(root, 80);
    if (f.slices.size() != 2 || f.slices[0].clip.size.height != (override ? 80 : 40) ||
        f.slices[1].clip.size.height != (override ? 20 : 60))
      throw std::runtime_error("inherited widows or a local override was ignored");
  }
}

void partial() {
  for (int orphans : {1, 2}) {
    auto root = grid().w(25).grid_breaks({.orphans=orphans})
        .child(div().h(70)).child(lines({30,30,30})).build();
    const auto f = columns(root);
    const bool cut = orphans == 1;
    if (f.slices.size() != (cut ? 3 : 2) || f.slices[1].page_index != !cut ||
        f.slices[1].clip.size.height != (cut ? 30 : 90) || f.content_extent != (cut ? 160 : 190))
      throw std::runtime_error("orphan minimum not applied at a partially filled column");
  }
}

void continuation() {
  auto root = grid().w(25).grid_template(parse_grid_template("grid-template-rows:auto auto 170px").value())
      .grid_breaks(parse_grid_placement("orphans:1").value().breaks)
      .child(lines({80,30})).child(lines({60,30})).child(div()).build();
  const auto f = columns(root);
  const auto& s = f.slices;
  if (f.page_count != 4 || f.content_extent != 400 || f.overflow_extent != 400 ||
      s.size() != 6 || s[2].page_index != 1 || s[2].offset != 30 || s[2].clip.size.height != 60 ||
      s[3].page_index != 2 || s[4].offset != 30 || s[4].clip.size.height != 70 ||
      s[5].page_index != 3 || s[5].clip.size.height != 100 || f.background_fills.size() != 2)
    throw std::runtime_error("a fixed trailing track did not use the remainder after a line continuation");
}
} // namespace

int main() {
  int failures = 0;
  for (auto check : {inheritance, partial, continuation}) {
    try { check(); }
    catch (const std::exception& e) { std::cerr << e.what() << '\n'; ++failures; }
  }
  return failures;
}
