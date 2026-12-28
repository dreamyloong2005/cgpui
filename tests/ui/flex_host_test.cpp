#include "cgpui/ui/element_builder_core.hpp"
#include "cgpui/ui/element_image_nodes.hpp"
#include "cgpui/ui/flex_table.hpp"
#include "cgpui/ui/paint.hpp"
#include "flex_block_margin_cases.hpp"
#include "flex_collapse_cases.hpp"
#include "flex_hit_cases.hpp"
#include "flex_image_paint_cases.hpp"
#include "flex_overflow_edge_cases.hpp"
#include "flex_nested_baseline_cases.hpp"
#include "flex_sideways_cases.hpp"

#include <iostream>
#include <stdexcept>

namespace {
using namespace cgpui;

void require(bool ok, const char* message) {
  if (!ok) throw std::runtime_error(message);
}

class Table final : public StyledElement, public FlexTableMeasurement {
 public:
  using StyledElement::StyledElement;
  FlexTableMetrics flex_table_metrics(Size, DpiScale) const override {
    return {{80, 10}, {120, 20}, {0, 30}};
  }
};

void table_wrapper() {
  Style box;
  box.preferred_size = {20, 25};
  box.max_size.width = 50;
  auto table = std::make_unique<Table>(box);
  table->set_flex_item({.basis={FlexBasisKind::length, 40}});
  FlexElement row(FlexStyle{});
  row.append_child(std::move(table));
  const auto size = row.layout({}).size;
  require(size.width == 80 && size.height == 55, "table minimum or caption lost");
  row.set_css_style({.direction=FlexFlow::column});
  const auto vertical = row.layout({}).size;
  require(vertical.width == 80 && vertical.height == 70, "basis must size the table, not its wrapper");
}

void decorated_image() {
  FlexElement root(FlexStyle{});
  ImageAssetDescriptor asset;
  asset.id = {1};
  asset.logical_size = {15, 10};
  Style style;
  style.border_width = edges(1);
  auto image = std::make_unique<ImageElement>(ImageElementKind::image, image_source(asset), StyleState{.base=style});
  image->set_flex_item({.inline_block=true});
  const auto* leaf = image.get();
  root.append_child(std::make_unique<StyledElement>(Style{}, std::move(image)));
  const auto size = root.layout({}).size;
  const auto box = leaf->layout_bounds().value();
  require(box.size.width == 17 && box.size.height == 12 && size.width == 17 && size.height == 12,
          "replaced inline border must surround, not consume, its intrinsic dimensions");
}

void clip() {
  auto tree = div().css_flex().overflow_hidden().size(30, 10)
      .child(div().size(50, 10).flex_shrink(0).bg(rgb(0, 128, 0))).build();
  (void)tree->layout({});
  PaintList paint;
  tree->paint(paint);
  paint.fill_rect({.size={50, 20}}, rgb(1, 2, 3));
  const auto commands = paint.commands();
  require(commands.size() == 2 && commands[0].clip_rect && commands[0].clip_rect->size.width == 30 &&
          !commands[1].clip_rect, "overflow:hidden must clip only the subtree");
}
} // namespace

int main() {
  try {
    table_wrapper();
    decorated_image();
    flex_image_paint_cases::run();
    flex_overflow_edges::run();
    clip();
    flex_hit_cases::overflow();
    flex_collapse_cases::run();
    flex_nested_baseline_cases::run();
    flex_sideways_cases::alignment();
    flex_sideways_cases::block_and_scroll();
    flex_block_margin_cases::run();
  } catch (const std::exception& ex) {
    std::cerr << ex.what() << '\n';
    return 1;
  }
}
