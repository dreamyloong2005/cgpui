#include "cgpui/ui/grid_fragment_flow.hpp"
#include "grid_test_support.hpp"

#include <iostream>

namespace {
using namespace cgpui;
using B = GridBreak;
using Host = GridFragmentainer;

void repeated(B side, bool rtl) {
  auto t = parse_grid_template("grid:20px 20px 20px / 20px;row-gap:3px").value();
  t.rtl = rtl;
  const auto root = grid().grid_template(t).grid_breaks({.avoid_inside=true})
      .child(div()).child(div().grid_breaks({.before=side})).child(div().grid_breaks({.before=side})).build();
  const auto& node = grid_test::grid_node(root);
  const auto layout = node.layout_grid({});
  const auto pages = layout.fragments(100).value();
  const auto flow = layout_grid_fragment_flow(node, {}, {100}).value();
  const bool recto = side == B::recto || (rtl ? side == B::left : side == B::right);
  const std::size_t middle = recto ? 2 : 1;
  // A repeat of the same side must skip one page, regardless of which
  // side the host starts on. A skipped page consumes no clip or gutter.
  if (flow.slices.at(2).page_index != flow.slices.at(1).page_index + 2)
    throw std::runtime_error("successive same-side breaks resumed on opposite pages");
  if (flow.slices.at(1).page_index != middle || flow.page_count != middle + 3 ||
      flow.content_extent != 20 + (middle + 2) * 100 || pages.size() != flow.page_count ||
      !pages.front().forced_after || !pages[middle].forced_after || pages[middle].block_offset != 23 ||
      pages[middle+1].clip.size.height || pages[middle+1].remaining != 20 ||
      pages.back().block_offset != 46 || pages.back().clip.size.height != 20 ||
      layout.fragments(100,100,Host::column).value().size() != 1 ||
      layout_grid_fragment_flow(node, {}, {100, {}, Host::region}).value().page_count != 1)
    throw std::runtime_error("side request lost its page context, source extent, or progression");
}

void conflicts() {
  // The following row's before wins over the preceding row's after,
  // even when placed earlier in source order. A generic force cannot
  // erase the side, and an edge request propagates out to the host.
  auto root = grid().grid_template(parse_grid_template("grid:20px 20px / 20px 20px").value())
      .child(div().row_start(2).grid_breaks({.before=B::right,.after=B::left}))
      .child(div().row_start(1).grid_breaks({.before=B::recto,.after=B::left}))
      .child(div().row_start(2).grid_breaks({.before=B::page})).build();
  const auto state = grid_test::grid_node(root).layout_grid({});
  if (state.fragments(100).value().size() != 3 || state.row_breaks != std::vector(3, B::force) ||
      grid_page_sides(state) != std::vector{B::recto, B::right, B::left})
    throw std::runtime_error("side conflict did not retain the winning forced break");
}

void host() {
  // The host can start on verso in a right-to-left spread even if
  // the Grid itself is LTR. The initial 20px fills the current page.
  auto root = grid().grid_template(parse_grid_template("grid:20px / 20px 20px").value())
      .child(div()).child(div().grid_breaks({.before=B::right})).build();
  const auto& node = grid_test::grid_node(root);
  const GridPageSequence pages{.first_recto=false, .recto_left=true};
  const auto layout = node.layout_grid({});
  const auto parts = grid_page_fragments(layout, 100, 20, pages, true).value();
  const auto flow = layout_grid_fragment_flow(node, {}, {100, 20.f, Host::page, true, pages}).value();
  if (parts.size() != 3 || parts.at(1).clip.size.width || parts[1].clip.origin.x != 20 ||
      parts[1].forced_after || flow.slices.at(0).offset != 80 || flow.slices.at(1).page_index != 2 ||
      flow.page_count != 3 || flow.content_extent != 140 || grid_page_sides(layout, true)[1] != B::right)
    throw std::runtime_error("host page progression did not apply across an exact-fit boundary");
}

void empty() {
  auto root = grid().grid_template(parse_grid_template("grid:0px 0px 0px / 20px").value())
      .child(div().row_start(2).grid_breaks({.before=B::recto, .after=B::recto})).build();
  auto flow = layout_grid_fragment_flow(grid_test::grid_node(root), {}, {100}).value();
  if (flow.continuous.fragments(100).value().size() != 5 || flow.page_count != 5 ||
      flow.content_extent != 400 || flow.slices.at(0).page_index != 2)
    throw std::runtime_error("empty track consumed or cancelled a required page side");
}

void vertical() {
  // Vertical documents follow block progression, not direction.
  for (bool rtl : {false, true}) {
    auto t = parse_grid_template("grid:20px 20px / 20px;writing-mode:vertical-rl").value();
    t.rtl = rtl;
    auto root = grid().grid_template(t).child(div())
        .child(div().grid_breaks({.before=B::left})).build();
    const auto& node = grid_test::grid_node(root);
    const auto parts = node.layout_grid({}).fragments(100).value();
    if (parts.size() != 3 || parts[0].clip.origin.x != 20 || parts[1].clip.origin.x != 20 ||
        parts[1].clip.size.width || parts[2].clip.origin.x ||
        layout_grid_fragment_flow(node, {}, {100}).value().slices.at(1).page_index != 2)
      throw std::runtime_error("vertical Grid lost its page progression or reverse blank origin");
  }
}

} // namespace

int main() {
  try {
    for (bool rtl : {false, true})
      for (auto side : {B::left, B::right, B::recto, B::verso}) repeated(side, rtl);
    conflicts();
    host();
    empty();
    vertical();
  } catch (const std::exception& e) {
    std::cerr << e.what() << '\n';
    return 1;
  }
}
