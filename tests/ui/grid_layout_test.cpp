#include "cgpui/prelude.hpp"

#include <cmath>
#include <iostream>
#include <optional>
#include <utility>

namespace {

bool matches(std::optional<cgpui::Rect> actual, cgpui::Rect expected) {
  return actual && std::abs(actual->origin.x - expected.origin.x) < 0.001F &&
         std::abs(actual->origin.y - expected.origin.y) < 0.001F &&
         std::abs(actual->size.width - expected.size.width) < 0.001F &&
         std::abs(actual->size.height - expected.size.height) < 0.001F;
}

bool holy_grail() {
  auto grid = cgpui::div()
                  .grid().grid_cols(5).grid_rows(5).gap(5).size(520, 270).p(7)
                  .child(cgpui::div().col_span_full())
                  .child(cgpui::div())
                  .child(cgpui::div().col_span(3).row_span(3))
                  .child(cgpui::div().row_span(3))
                  .child(cgpui::div().col_span_full())
                  .build();
  const auto output = grid->layout({});
  const auto& items = dynamic_cast<const cgpui::GridElement&>(*grid).children();
  return output.size.width == 534 && output.size.height == 284 &&
         matches(items[0]->layout_bounds(), {{7, 7}, {520, 50}}) &&
         matches(items[1]->layout_bounds(), {{7, 62}, {100, 50}}) &&
         matches(items[2]->layout_bounds(), {{112, 62}, {310, 160}}) &&
         matches(items[3]->layout_bounds(), {{427, 62}, {100, 160}}) &&
         matches(items[4]->layout_bounds(), {{7, 227}, {520, 50}});
}

bool placement() {
  auto root = cgpui::grid().size(310, 110).grid_cols(3).grid_rows(3).gap(5)
                  .child(cgpui::div().col_span(2))
                  .child(cgpui::div().row_start(1).col_start(2).col_end(-1))
                  .child(cgpui::div().row_start(1).focusable())
                  .child(cgpui::div().col_start(3).row_span(2))
                  .child(cgpui::div().col_end(3))
                  .build();
  (void)root->layout({});
  const auto& items = dynamic_cast<const cgpui::GridElement&>(*root).children();
  return matches(items[0]->layout_bounds(), {{0, 115.0F / 3}, {205, 100.0F / 3}}) &&
         matches(items[1]->layout_bounds(), {{105, 0}, {205, 100.0F / 3}}) &&
         matches(items[2]->layout_bounds(), {{0, 0}, {100, 100.0F / 3}}) &&
         matches(items[3]->layout_bounds(), {{210, 115.0F / 3}, {100, 215.0F / 3}}) &&
         matches(items[4]->layout_bounds(), {{105, 230.0F / 3}, {100, 100.0F / 3}});
}

bool mixed_tracks() {
  using Track = cgpui::GridTrack;
  auto root = cgpui::grid().w_pct(100).gap(4)
                  .grid_cols({Track::px(20), Track::auto_size(),
                              Track::fr(), Track::fr(2)})
                  .child(cgpui::div().h(15))
                  .child(cgpui::div().size(30, 7))
                  .child(cgpui::div())
                  .child(cgpui::div())
                  .child(cgpui::div().col_span_full().h(12))
                  .build();
  const auto& items = dynamic_cast<const cgpui::GridElement&>(*root).children();
  const auto output = root->layout({.constraints = {.max_size = {212, 200}}});
  if (output.size.height != 31 ||
      !matches(items[1]->layout_bounds(), {{24, 0}, {30, 15}}) ||
      !matches(items[2]->layout_bounds(), {{58, 0}, {50, 15}}) ||
      !matches(items[3]->layout_bounds(), {{112, 0}, {100, 15}}) ||
      !matches(items[4]->layout_bounds(), {{0, 19}, {212, 12}})) return false;
  (void)root->layout({.constraints = {.max_size = {122, 200}}});
  return matches(items[3]->layout_bounds(), {{82, 0}, {40, 15}});
}

bool margin_paint_and_hit() {
  using namespace cgpui;
  Style s;
  s.margin = {.top=3, .right=7, .bottom=5, .left=11};
  s.background_color = rgb(255, 0, 0);
  auto item = std::make_unique<StyledElement>(s);
  item->assign_id({42});
  auto* child = item.get();
  auto root = div().css_grid().grid_cols(1).grid_rows(1).size(80, 40)
      .child(std::move(item)).build();
  root->assign_id({41});
  (void)root->layout({});
  root->place_layout({{10, 20}, {80, 40}});
  PaintList paint;
  root->paint(paint);
  const auto commands = paint.commands();
  return matches(child->layout_bounds(), {{10, 20}, {80, 40}}) &&
      commands.size() == 1 && matches(commands[0].solid_rect.rect, {{21, 23}, {62, 32}}) &&
      root->hit_test({18, 35}).value == 41 && root->hit_test({22, 24}).value == 42 &&
      root->hit_test({84, 50}).value == 41 && root->hit_test({50, 57}).value == 41;
}

bool nested_paint_and_hit() {
  auto inner = cgpui::div().size(10, 8).bg(cgpui::rgb(255, 0, 0)).build();
  auto* leaf = inner.get();
  leaf->assign_id({31});
  auto overlay = cgpui::div().absolute().left(102).top(6)
                     .size(8, 6).z_index(2).bg(cgpui::rgb(0, 0, 255)).build();
  overlay->assign_id({32});
  auto grid = cgpui::grid().grid_cols(2).grid_rows(1).size(100, 20).p(5)
                  .child(std::move(overlay))
                  .child(cgpui::div())
                  .child(cgpui::h_flex().justify_end().child(std::move(inner)))
                  .build();
  (void)grid->layout({});
  grid->place_layout({{15, 10}, {110, 30}});
  cgpui::PaintList paint;
  grid->paint(paint);
  const auto commands = paint.commands();
  return matches(leaf->layout_bounds(), {{110, 15}, {10, 8}}) &&
         grid->hit_test({111, 17}).value == 31 &&
         grid->hit_test({119, 17}).value == 32 &&
         commands.size() == 2 &&
         matches(commands[0].solid_rect.rect, {{110, 15}, {10, 8}}) &&
         matches(commands[1].solid_rect.rect, {{117, 16}, {8, 6}});
}

bool nested_cost(bool wrapped, bool shared = false, bool transfer = false) {
  class Probe final : public cgpui::Element {
   public:
    mutable int calls = 0;
    cgpui::LayoutOutput layout(cgpui::LayoutInput input) const override {
      ++calls;
      const auto size = cgpui::constrain_size({12, 8}, input.constraints);
      set_layout_bounds({.size = size});
      return {.size = size};
    }
  };
  auto probe = std::make_unique<Probe>();
  const auto* leaf = probe.get();
  cgpui::AnyElement root = std::move(probe);
  for (int i = 0; i < 8; ++i) {
    if (transfer) {
      root = cgpui::div().css_grid().h(8).grid_placement({.aspect_ratio = cgpui::GridAspectRatio{3, 2}})
          .child(std::move(root)).build();
      continue;
    }
    auto next = cgpui::div().css_grid().grid_cols(1).child(std::move(root));
    if (shared && i != 7) root = std::move(next).subgrid_cols().build();
    else if (wrapped)
      root = std::move(next).focusable().justify_items(cgpui::GridAlign::start).build();
    else root = std::move(next).build();
  }
  (void)root->layout({});
  return matches(leaf->layout_bounds(), {{0, 0}, {12, 8}}) && leaf->calls <= (transfer ? 128 : 18);
}

bool box_contents() {
  auto first = cgpui::div().size(12, 8).build();
  auto second = cgpui::div().size(20, 10).build();
  auto* a = first.get();
  auto* b = second.get();
  auto grid = cgpui::grid().grid_cols(1).grid_rows(1).size(100, 40)
                  .child(cgpui::div().p(4).gap(2)
                             .child(std::move(first)).child(std::move(second)))
                  .build();
  (void)grid->layout({});
  return matches(a->layout_bounds(), {{4, 4}, {12, 8}}) &&
         matches(b->layout_bounds(), {{4, 14}, {20, 10}});
}

bool intrinsic_and_wrapping() {
  auto root = cgpui::grid().grid_cols(2).gap(2)
                  .child(cgpui::div().size(10, 15))
                  .child(cgpui::div().size(25, 20))
                  .child(cgpui::div().col_span(2).size(72, 8))
                  .build();
  const auto output = root->layout({});
  const auto& items = dynamic_cast<const cgpui::GridElement&>(*root).children();
  if (output.size.width != 72 || output.size.height != 30 ||
      !matches(items[1]->layout_bounds(), {{37, 0}, {35, 20}})) return false;

  auto wrapped = cgpui::grid().grid_cols(2).w(84).gap(4)
                     .child(cgpui::label("wrap wrap wrap wrap").build())
                     .child(cgpui::div())
                     .child(cgpui::div().h(10))
                     .build();
  auto reference = cgpui::label("wrap wrap wrap wrap").build();
  const auto line = reference->layout({});
  const auto expected = reference->layout({.constraints = {.max_size = {40, 500}}});
  (void)wrapped->layout({});
  const auto& rows = dynamic_cast<const cgpui::GridElement&>(*wrapped).children();
  return expected.size.height > line.size.height &&
         matches(rows[2]->layout_bounds(), {{0, expected.size.height + 4}, {40, 10}});
}

} // namespace

int main() {
  if (!holy_grail()) {
    std::cerr << "grid: five-track layout or spans incorrect\n";
    return 1;
  }
  if (!placement()) {
    std::cerr << "grid: explicit lines or auto-placement incorrect\n";
    return 2;
  }
  if (!mixed_tracks()) {
    std::cerr << "grid: mixed tracks or resize incorrect\n";
    return 3;
  }
  if (!margin_paint_and_hit()) {
    std::cerr << "grid: margins should affect layout but not background and hit area\n";
    return 1;
  }
  if (!nested_paint_and_hit()) {
    std::cerr << "grid: nested coordinates, painting or hit testing incorrect\n";
    return 4;
  }
  if (!intrinsic_and_wrapping()) {
    std::cerr << "grid: intrinsic sizing or wrapped row height incorrect\n";
    return 5;
  }
  if (!box_contents()) {
    std::cerr << "grid: cell constraints leaked to grandchildren\n";
    return 6;
  }
  if (!nested_cost(false) || !nested_cost(true) || !nested_cost(false, true) ||
      !nested_cost(false, false, true)) {
    std::cerr << "grid: deep grids must not remeasure identical subtrees exponentially\n";
    return 7;
  }
}
