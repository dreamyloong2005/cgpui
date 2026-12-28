#include "grid_test_support.hpp"
#include "cgpui/ui/element_layout_nodes.hpp"

#include <iostream>

namespace {
using namespace cgpui;

void same(Rect actual, Rect expected) {
  if (actual.origin.x != expected.origin.x || actual.origin.y != expected.origin.y ||
      actual.size.width != expected.size.width || actual.size.height != expected.size.height)
    throw std::runtime_error("unexpected border or child: " + std::to_string(actual.origin.x) + "," +
        std::to_string(actual.origin.y) + " size " + std::to_string(actual.size.width) + " x " +
        std::to_string(actual.size.height));
}

void boxes(bool absolute) {
  auto child = std::make_unique<FlexElement>(FlexStyle{});
  auto& flex = *child;
  flex.assign_id({23});
  flex.set_box_style(Style{.background_color = rgb(1, 2, 3)});
  flex.append_child(div().size(10, 10).build());
  if (absolute) flex.set_position(Position::absolute);
  auto root = grid().grid_template(parse_grid_template("grid:80px / 100px").value())
      .child(std::move(child)).build();
  const auto check = [&](std::string css, Rect outer, Rect border, Point origin) {
    flex.set_grid_placement(parse_grid_placement(css + ";grid-area:1/1/2/2").value());
    (void)root->layout({});
    same(*flex.layout_bounds(), outer);
    same(*flex.children().front()->layout_bounds(), {origin, {10, 10}});
    PaintList list;
    flex.paint(list);
    if (list.commands().size() != 1) throw std::runtime_error("missing Flex paint");
    same(list.commands().front().solid_rect.rect, border);
    const auto p = border.origin;
    if (flex.hit_test({p.x - 1, p.y}).value || flex.hit_test({p.x, p.y}).value != 23 ||
        flex.box_style().padding.top || flex.box_style().margin.left)
      throw std::runtime_error("paint/hit mismatch or authored box changed");
  };
  check("width:30px;height:20px;padding:10%;place-self:start", {{0, 0}, {50, 40}},
        {{0, 0}, {50, 40}}, {10, 10});
  check("width:30px;height:20px;padding:10%;margin:10px;place-self:center", {{15, 10}, {70, 60}},
        {{25, 20}, {50, 40}}, {35, 30});
  check("width:30px;height:20px;margin:5px 10px 15px 20px;place-self:end", {{40, 40}, {60, 40}},
        {{60, 45}, {30, 20}}, {60, 45});
  if (!absolute)
    check("margin:10%;padding:5%", {{0, 0}, {100, 80}}, {{10, 10}, {80, 60}}, {15, 15});
  check("width:30px;height:20px;place-self:start", {{0, 0}, {30, 20}},
        {{0, 0}, {30, 20}}, {0, 0});
}

void orthogonal() {
  auto child = std::make_unique<FlexElement>(FlexStyle{});
  auto& flex = *child;
  flex.set_grid_placement(parse_grid_placement(
      "padding:10%;margin:5%;width:30px;height:20px;place-self:start").value());
  flex.append_child(div().size(10, 10).build());
  auto root = grid().grid_template(parse_grid_template("grid:100px / 80px;writing-mode:vertical-lr").value())
      .child(std::move(child)).build();
  (void)root->layout({});
  same(*flex.layout_bounds(), {{0, 0}, {54, 44}});
  same(*flex.children().front()->layout_bounds(), {{12, 12}, {10, 10}});
}
} // namespace

int main() {
  try {
    boxes(false);
    boxes(true);
    orthogonal();
  } catch (const std::exception& error) {
    std::cerr << error.what() << '\n';
    return 1;
  }
}
