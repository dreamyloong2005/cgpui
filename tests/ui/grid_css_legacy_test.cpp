#include "grid_test_support.hpp"

#include <iostream>

namespace {
using namespace cgpui;

void grammar() {
  for (const std::string side : {"left", "center", "right"}) {
    for (const auto& order : {"LeGaCy " + side, side + " LEGACY"}) {
      const auto css = "place-items:safe start " + order;
      const auto g = parse_grid_template(css).value();
      const auto expected = "legacy " + side;
      if (g.legacy_justify_items != GridLegacy::position || !g.computed_justify_items().legacy ||
          grid_css_value(css, "justify-items").value() != expected ||
          grid_css_value("justify-items:" + order, "justify-items", {}, true).value() != expected ||
          grid_css_text(css).value() != "place-items: safe start " + expected + ";" ||
          grid_css_value(serialize_grid_css(g), "place-items").value() != "safe start " + expected)
        throw std::runtime_error("legacy position was not canonicalized");
    }
  }
  const auto bare = parse_grid_template("place-items:center legacy").value();
  if (bare.legacy_justify_items != GridLegacy::bare || bare.justify_items != GridAlign::normal ||
      bare.computed_justify_items().legacy ||
      grid_css_value(serialize_grid_css(bare), "place-items").value() != "center legacy" ||
      grid_css_value("place-items:center legacy", "place-items", {}, true).value() != "center normal")
    throw std::runtime_error("bare legacy consumed the align-items keyword or failed to compute to normal");
  for (auto bad : {"justify-items:legacy start", "justify-items:legacy normal", "justify-items:legacy legacy",
                   "justify-items:left legacy right", "justify-items:legacy safe left", "justify-items:safe left legacy",
                   "justify-items:legacy 'left'", "place-items:legacy left", "place-items:normal left legacy legacy",
                   "align-items:legacy", "justify-content:legacy center", "place-content:end legacy"})
    if (parse_grid_template(bad) || grid_css_text(bad))
      throw std::runtime_error("invalid legacy container alignment");
  for (auto bad : {"justify-self:legacy center", "place-self:start legacy", "align-self:legacy"})
    if (parse_grid_placement(bad) || grid_css_text(bad))
      throw std::runtime_error("legacy must not be used in self alignment");
}

void inheritance() {
  const auto parent = parse_grid_template("justify-items:legacy right").value();
  const GridCssContext ctx{.inherited_justify_items=parent.computed_justify_items()};
  for (auto rule : {"", "justify-items:legacy", "justify-items:inherit", "justify-items:initial",
                    "justify-items:unset", "justify-items:revert-layer", "place-items:initial",
                    "place-items:center legacy", "justify-items:legacy!important;place-items:end"}) {
    const GridCssRule path[] = {{"justify-items:right legacy"}, {rule}, {"align-items:end"}};
    const auto g = parse_grid_template(rule, ctx).value();
    if (g.justify_items != GridAlign::right || !g.computed_justify_items().legacy ||
        grid_css_value(rule, "justify-items", ctx, true).value() != "legacy right" ||
        grid_computed_value(path, "place-items").value() != "end legacy right")
      throw std::runtime_error(std::string("lost ancestor legacy through: ") + rule);
  }
  const GridCssRule path[] = {{"justify-items:legacy left"}, {"place-items:unsafe center"},
                              {"justify-items:inherit"}, {"justify-items:legacy"}};
  const auto ordinary = parse_grid_template(path[1].declarations, ctx).value();
  const GridCssContext ordinary_ctx{.inherited_justify_items=ordinary.computed_justify_items()};
  const auto inherited = parse_grid_template("justify-items:inherit", ordinary_ctx).value();
  if (ordinary.legacy_justify_items != GridLegacy::none || inherited.justify_items != GridAlign::center ||
      !inherited.unsafe_justify_items || parse_grid_template("", ordinary_ctx).value().justify_items != GridAlign::normal ||
      grid_computed_value(std::span(path).first(3), "justify-items").value() != "unsafe center" ||
      grid_computed_value(path, "justify-items").value() != "normal")
    throw std::runtime_error("legacy propagated across a non-legacy value or suppressed explicit inherit");
}

void auto_placement() {
  for (auto dir : {"ltr", "rtl"}) {
    auto g = parse_grid_template(std::string("grid:20px / 80px;direction:") + dir +
                                 ";justify-items:unsafe center;justify-items:right legacy").value();
    auto root = grid().grid_template(g).child(div().size(20,10)).build();
    (void)root->layout({});
    grid_test::expect(root, 0, {{60,0},{20,10}});
    if (g.unsafe_justify_items) throw std::runtime_error("legacy did not replace unsafe");
    auto changed = grid().grid_template(g).justify_items(GridAlign::left).build();
    if (grid_test::grid_node(changed).grid_template().legacy_justify_items != GridLegacy::none)
      throw std::runtime_error("builder replacement left a legacy marker");
  }
}
} // namespace

int main() {
  try {
    grammar();
    inheritance();
    auto_placement();
  } catch (const std::exception& e) {
    std::cerr << e.what() << '\n';
    return 1;
  }
}
