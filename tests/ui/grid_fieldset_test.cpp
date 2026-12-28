#include "cgpui/ui/grid_fieldset.hpp"
#include "cgpui/ui/grid_subgrid_scroll.hpp"
#include "cgpui/ui/paint.hpp"

#include <iostream>
#include <stdexcept>

namespace {
using namespace cgpui;

void require(bool ok, const char* message) {
  if (!ok) throw std::runtime_error(message);
}

void anonymous_content() {
  Style style;
  style.margin = EdgeSizes::axes(2, 3);
  style.padding = EdgeSizes::axes(7, 4);
  style.border_width = EdgeSizes::all(2);
  style.preferred_size = {60, 32};
  style.overflow = Overflow::hidden;
  style.background_color = rgb(200, 0, 0);
  GridFieldsetElement field(parse_grid_template("display:inline-grid;grid:auto / 1fr").value(), style);
  auto& content = field.content();
  require(!field.style().padding.left && field.style().overflow == Overflow::visible &&
          content.style().padding.left == 7 && content.style().overflow == Overflow::hidden &&
          !content.style().background_color && !content.style().border_width.left,
          "expected a separate anonymous content box");
  auto& box = content.children().emplace_back(std::make_unique<StyledElement>(Style{}));
  const auto size = field.layout({}).size;
  require(size.width == 82 && size.height == 50, "border, margin or padding counted twice");
  field.offset_layout({10, 20});
  const auto inner = field.content_bounds().value(), leaf = box->layout_bounds().value();
  require(inner.origin.x == 14 && inner.origin.y == 25 && inner.size.width == 74 && inner.size.height == 40,
          "anonymous fieldset bounds did not follow the outer border");
  require(leaf.origin.x == 21 && leaf.origin.y == 29 && leaf.size.width == 60 && leaf.size.height == 32,
          "padding or definite block size not transferred");
  PaintList paint;
  field.paint(paint);
  require(paint.commands().size() == 1 && paint.commands().front().solid_rect.rect.origin.x == 12,
          "fieldset background did not use its border box");
}

void gutters() {
  using Mode = GridOverflow;
  const auto template_css = parse_grid_template("grid:auto / subgrid").value();
  Style box;
  box.preferred_size = {80, 90};
  const GridScrollbarOptions options{Mode::automatic, Mode::hidden, {17, 13}};
  const auto steady = reserve_subgrid_scrollbars(template_css, box, options, true).value();
  require(steady.style.preferred_size.width == 63 && steady.style.preferred_size.height == 90 &&
          steady.reserved.right == 17 && !steady.vertical && !steady.horizontal,
          "hidden stable scrollbar must reserve space without painting a bar");
  const auto overflow = reserve_subgrid_scrollbars(template_css, box, options, true, true).value();
  require(overflow.style.preferred_size.height == 77 && overflow.reserved.bottom == 13 &&
          overflow.horizontal, "automatic scrollbar feedback did not reserve space");
  auto vertical = template_css;
  vertical.writing_mode = GridWritingMode::vertical_rl;
  vertical.rtl = true;
  const auto v = reserve_subgrid_scrollbars(vertical, box, options, true).value();
  require(v.reserved.top == 13 && !v.reserved.right && v.style.preferred_size.width == 80,
          "vertical stable gutter was not on the inline edge");
  box.percentage_size.height = 50;
  require(!reserve_subgrid_scrollbars(vertical, box, options, true), "accepted unresolved percentage");
}

void sharing() {
  GridElement outer(parse_grid_template("grid:0px 100px / 120px").value());
  Style style;
  style.border_width = EdgeSizes::all(2);
  auto item = std::make_unique<GridFieldsetElement>(parse_grid_template("grid:subgrid / auto").value(), style);
  auto& field = *item;
  field.set_grid_placement(parse_grid_placement("grid-row:1 / 3; margin-left:3px; padding-left:10%").value());
  auto& leaf = field.content().children().emplace_back(std::make_unique<StyledElement>(Style{}));
  leaf->set_grid_placement(parse_grid_placement("grid-row:2").value());
  outer.children().push_back(std::move(item));
  for (int w : {120, 180, 120}) {
    const auto css = "grid:0px 100px / " + std::to_string(w) + "px";
    outer.set_grid_template(parse_grid_template(css).value());
    const auto layout = outer.layout_grid({});
    require(layout.subgrids.size() == 1 && layout.subgrids[0].rows.subgrid &&
            layout.subgrids[0].rows.sizes.size() == 2, "fieldset isolated its anonymous subgrid");
    require(field.used_margin().left == 3 && field.content_bounds()->origin.x == 5 &&
            leaf->layout_bounds()->origin.x == 5 + w / 10, "percentage padding lost the fieldset basis");
  }
}

} // namespace

int main() {
  try {
    anonymous_content();
    gutters();
    sharing();
  } catch (const std::exception& e) {
    std::cerr << e.what() << '\n';
    return 1;
  }
}
