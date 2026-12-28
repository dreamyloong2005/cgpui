#include "grid_test_support.hpp"

#include <algorithm>
#include <iostream>

namespace {
using namespace cgpui;
using grid_test::grid_node;

void declarations() {
  const auto source = "min-inline-size:max-content;max-inline-size:min-content;"
                      "max-block-size:fit-content;min-block-size:min-content";
  const auto css = serialize_grid_css(parse_grid_template(source).value());
  const auto copy = parse_grid_template(css).value();
  if (copy.inline_limits.minimum != GridSizing::max_content ||
      copy.inline_limits.maximum != GridSizing::min_content ||
      copy.block_limits.minimum != GridSizing::min_content ||
      copy.block_limits.maximum != GridSizing::fit_content ||
      grid_css_value(source, "max-block-size", {}, true).value() != "fit-content" ||
      grid_css_value("max-inline-size:initial", "max-inline-size", {}, true).value() != "none" ||
      grid_css_value("min-block-size:unset", "min-block-size", {}, true).value() != "auto" ||
      parse_grid_template("min-inline-size:none") || parse_grid_template("max-block-size:auto") ||
      parse_grid_template("unknown-size:fit-content"))
    throw std::runtime_error("logical Grid sizing properties");
}

void check(const AnyElement& root, float w, float h, LayoutInput input = {}) {
  const auto size = grid_node(root).layout_grid(input).box.size;
  if (size.width != w || size.height != h)
    throw std::runtime_error("expected " + std::to_string(w) + "x" + std::to_string(h) +
        ", got " + std::to_string(size.width) + "x" + std::to_string(size.height));
}

void flex_limits() {
  for (const auto axis : {"inline", "block"}) {
    const bool columns = std::string_view(axis) == "inline";
    std::string css = columns
        ? "grid:50px / minmax(10px,1fr) minmax(10px,4fr);column-gap:33px"
        : "grid:minmax(10px,1fr) minmax(10px,4fr) / 50px;row-gap:33px";
    css += std::string(";min-") + axis + "-size:max-content;max-" + axis + "-size:min-content";
    auto root = div().grid_template(parse_grid_template(css).value()).p(2).m(3)
        .size(columns ? 4 : 50, columns ? 50 : 4).child(div()).child(div()).build();
    check(root, columns ? 93 : 60, columns ? 60 : 93);
    grid_test::expect(root, 1, columns ? Rect{{48, 5}, {40, 50}} : Rect{{5, 48}, {50, 40}});
  }
}

void resized_repeat_minimum() {
  for (bool width : {false, true}) {
    auto grid = div().grid_template(parse_grid_template(width
        ? "display:inline-grid;grid-template-columns:repeat(auto-fill,50px)"
        : "display:inline-grid;grid-template-rows:repeat(auto-fill,50px)").value()).build();
    for (float bound : {0.F, 60.F, 101.F, 25.F}) {
      LayoutInput input;
      (width ? input.constraints.min_size.width : input.constraints.min_size.height) = bound;
      const auto result = grid_node(grid).layout_grid(input);
      const auto count = (width ? result.columns : result.rows).sizes.size();
      if (count != (bound > 100 ? 3 : bound > 50 ? 2 : 1))
        throw std::runtime_error("stale auto-repeat after a containing block resize");
    }
  }
}

void constraints() {
  auto css = [](std::string value) {
    return div().grid_template(parse_grid_template(
        "grid:minmax(30px,40px) / minmax(12px,32px);" + value).value());
  };
  auto capped = css("max-inline-size:min-content;max-block-size:max-content").size(80, 90).build();
  check(capped, 12, 40);
  auto vertical = css("writing-mode:vertical-rl;min-inline-size:max-content;"
                      "max-block-size:min-content").size(80, 3).build();
  check(vertical, 30, 32);
  auto fit = css("min-inline-size:fit-content").size(2, 40).build();
  for (float offered : {20.0F, 70.0F, 2.0F, 25.0F})
    check(fit, std::clamp(offered, 12.0F, 32.0F), 40,
          {.constraints = {.max_size = {offered, 100}}});
}

void logical_stretch() {
  const std::string source = "inline-size:stretch;block-size:stretch";
  const auto style = parse_grid_template(source).value();
  if (parse_grid_template(serialize_grid_css(style)).value().block_sizing != GridSizing::stretch ||
      grid_css_value(source, "inline-size", {}, true).value() != "stretch")
    throw std::runtime_error("logical stretch lost during serialization");
  const auto fill = div().grid_template(style).m(4).p(6).build();
  check(fill, 85, 46, {.constraints = {.max_size = {85, 46}}});
  auto maximum = div().grid_template(parse_grid_template(
      "inline-size:fit-content;grid-template-columns:repeat(auto-fill,40px);"
      "max-inline-size:stretch").value()).m(4).p(6).build();
  auto minimum = div().grid_template(parse_grid_template(
      "writing-mode:vertical-lr;inline-size:fit-content;grid-template-columns:repeat(auto-fill,40px);"
      "min-inline-size:stretch").value()).m(4).p(6).build();
  for (float room : {145.F, 105.F, 60.F}) {
    LayoutInput input{.constraints = {.max_size = {room, room}}};
    const auto count = static_cast<std::size_t>((room - 20) / 40);
    if (grid_node(maximum).layout_grid(input).columns.sizes.size() != count ||
        grid_node(minimum).layout_grid(input).columns.sizes.size() != count + (room != 60))
      throw std::runtime_error("stretch repeat limit ignored margin box or physical axis");
  }
  if (grid_node(minimum).layout_grid({}).columns.sizes.size() != 1)
    throw std::runtime_error("indefinite stretch retained a previous constraint");
}

void wrapped_content() {
  struct Run final : StyledElement {
    Run() : StyledElement(Style{}) {}
    LayoutOutput layout(LayoutInput input) const override {
      float h = input.constraints.max_size.width < 60 ? 30.0F : 10.0F;
      auto size = constrain_size({60, h}, input.constraints);
      set_layout_bounds({.size = size});
      return {.size = size};
    }
  };
  auto root = div().grid_template(parse_grid_template(
      "grid:auto/auto;min-inline-size:max-content;min-block-size:max-content").value())
      .size(20, 1).child(std::make_unique<Run>()).build();
  check(root, 60, 10);
  const auto& item = grid_node(root).children().front();
  item->set_grid_placement(parse_grid_placement("width:24px").value());
  check(root, 24, 30);
  item->set_grid_placement({});
  check(root, 60, 10);
}

} // namespace

int main() {
  try {
    declarations();
    flex_limits();
    constraints();
    logical_stretch();
    resized_repeat_minimum();
    wrapped_content();
  } catch (const std::exception& error) {
    std::cerr << error.what() << '\n';
    return 1;
  }
}
