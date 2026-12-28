#include "grid_test_support.hpp"

#include <iostream>

namespace {
using namespace cgpui;

void logical_sizes() {
  for (bool vertical : {true, false}) {
    const std::string mode = vertical ? "vertical-rl" : "horizontal-tb";
    const auto css = "width:7px; height:8px; inline-size:60%;block-size:30px;"
        "max-inline-size:40px; min-block-size:33px; writing-mode:" + mode;
    const auto p = parse_grid_placement(css);
    if (!p) throw std::runtime_error(p.error().message);
    auto root = div().css_grid().size(100, 80).child(div().grid_placement(*p)).build();
    (void)root->layout({});
    grid_test::expect(root, 0, {{}, vertical ? Size{33, 40} : Size{40, 33}});
    const auto local = parse_grid_placement("inline-size:20px!important;block-size:10px;"
        "width:25px;height:30px;writing-mode:" + mode).value();
    if (local.limits.width.value().pixels != (vertical ? 25 : 20) ||
        local.limits.height.value().pixels != (vertical ? 20 : 30))
      throw std::runtime_error("logical and physical item sizes did not cascade together");
  }
}

void logical_edges() {
  for (bool rtl : {false, true}) {
    for (std::string mode : {"horizontal-tb", "vertical-lr", "vertical-rl"}) {
      const auto css = "padding-block:3px 5px;margin-inline:auto 9px;"
          "inset-block-start:-2px;inset-inline:0 25%;writing-mode:" + mode +
          ";direction:" + (rtl ? "rtl" : "ltr");
      const auto p = parse_grid_placement(css).value();
      const bool h = mode == "horizontal-tb", rl = mode == "vertical-rl";
      const auto& m = p.auto_margins;
      const auto& pad = p.padding;
      const auto& off = p.inset;
      if ((h ? m.left : m.top) == rtl || (h ? m.right : m.bottom) != rtl ||
          (h ? (rtl ? p.margin.left : p.margin.right) : (rtl ? p.margin.top : p.margin.bottom)).value().pixels != 9 ||
          (h ? pad.top : rl ? pad.right : pad.left).value().pixels != 3 ||
          (h ? pad.bottom : rl ? pad.left : pad.right).value().pixels != 5 ||
          (h ? off.top : rl ? off.right : off.left).value().pixels != -2 ||
          (h ? (rtl ? off.left : off.right) : (rtl ? off.top : off.bottom)).value().percent != 25)
        throw std::runtime_error("logical edge did not follow the final axes");
      const auto normalized = serialize_grid_css(p);
      if (serialize_grid_css(parse_grid_placement(normalized).value()) != normalized)
        throw std::runtime_error("logical edges were not stable after physical serialization");
    }
  }
  const auto inherited = parse_grid_placement(
      "margin-inline:7px auto;margin-bottom:9px;direction:inherit;writing-mode:unset",
      {.inherited_writing_mode=GridWritingMode::vertical_lr, .inherited_rtl=true}).value();
  if (!inherited.auto_margins.top || inherited.margin.bottom.value().pixels != 9)
    throw std::runtime_error("logical declaration lost inherited writing mode or direction");
  const auto alias = parse_grid_placement(
      "margin-inline-start:auto!important;margin:3px;direction:rtl!important;direction:ltr").value();
  if (!alias.auto_margins.right || alias.margin.right || alias.margin.left.value().pixels != 3)
    throw std::runtime_error("logical and physical priorities diverged");
  for (auto bad : {"padding-inline:-2px", "margin-inline-start:1px 2px", "inset-block:1px 2px 3px",
                   "inset-inline-left:1px", "margin-block-:1px", "min-inline-size:1fr", "my-inline-size:3px"})
    if (parse_grid_placement(bad)) throw std::runtime_error("invalid logical item property");
}

void computed_boxes() {
  const auto css = "margin-inline:-1em auto;padding-block:5% 0;inset-inline:10px -2%;"
                   "writing-mode:vertical-rl;direction:rtl;inline-size:calc(40% + 2em);"
                   "min-block-size:2em;max-inline-size:80px";
  const auto check = [&](auto property, auto expected, bool computed = true) {
    const auto result = grid_css_value(css, property, {}, computed);
    if (!result) throw std::runtime_error(result.error().message);
    if (*result != expected)
      throw std::runtime_error(std::string(property) + " expected " + expected + ", got " + *result);
  };
  check("margin-inline", "-1em auto", false);
  check("margin-bottom", "", false);
  check("margin-bottom", "-16px");
  check("margin-inline", "-16px auto");
  check("margin", "auto 0px -16px");
  check("padding", "0px 5% 0px 0px");
  check("inset", "-2% auto 10px");
  check("height", "calc(40% + 32px)");
  check("min-width", "32px");
  check("max-height", "80px");
  const GridCssContext ctx{.inherited_writing_mode=GridWritingMode::vertical_lr, .inherited_rtl=true};
  const auto inherited = "margin-bottom:3px;direction:unset;writing-mode:inherit";
  const auto g = parse_grid_template("direction:inherit", ctx).value();
  if (!g.rtl || g.writing_mode != GridWritingMode::vertical_lr ||
      grid_css_value(inherited, "margin-inline-start", ctx, true).value() != "3px" ||
      grid_css_value(inherited, "writing-mode", ctx, true).value() != "vertical-lr" ||
      grid_css_value("", "direction", ctx, true).value() != "rtl")
    throw std::runtime_error("computed box did not follow the host writing context");
}

void declaration_order() {
  const auto css = "margin:1px; margin-inline:2px 3px; margin-left:4px;"
                   "padding-inline:5px 6px; padding:7px; padding-inline-end:8px";
  const auto text = grid_css_text(css).value();
  for (const auto& source : {std::string(css), text}) {
    if (grid_css_value(source, "margin-inline", {}, true).value() != "4px 3px" ||
        grid_css_value(source, "padding-inline", {}, true).value() != "7px 8px")
      throw std::runtime_error("cssText reordered logical and physical edges: " + source);
  }
  if (grid_css_text("margin-inline-start:1em;margin-inline-end:1em;inset-block:2px auto").value() !=
          "margin-inline: 1em; inset-block: 2px auto;" ||
      grid_css_value("padding:5px!important;padding-block:initial", "padding-block", {}, true).value() != "5px" ||
      grid_css_value("inset:7px;inset-inline:initial", "left", {}, true).value() != "auto" ||
      grid_css_value("width:7px;inline-size:unset", "width", {}, true).value() != "auto")
    throw std::runtime_error("shorthand or priority lost");
}

void inherited_aliases() {
  const GridCssRule path[] = {
      {"margin-left:1em!important;margin-right:22px;inline-size:30%;height:2em", {.em=11}},
      {"direction:rtl;writing-mode:vertical-lr;margin-inline-start:inherit!important;"
       "margin-bottom:8px;inline-size:inherit;block-size:9px;max-width:27px;max-block-size:inherit"}};
  if (grid_computed_value(path, "margin-bottom").value() != "11px" ||
      grid_computed_value(path, "height").value() != "30%" ||
      grid_computed_value(path, "max-width").value() != "none")
    throw std::runtime_error("inherit must read same-named parent property before mapping aliases");
  const GridCssRule cascade[] = {path[0], {"margin-inline-start:inherit;margin-left:3px"}};
  if (grid_computed_value(cascade, "margin-inline-start").value() != "3px")
    throw std::runtime_error("ancestor priority leaked into logical cascade");
}

} // namespace

int main() {
  try {
    logical_sizes();
    logical_edges();
    computed_boxes();
    declaration_order();
    inherited_aliases();
  } catch (const std::exception& e) {
    std::cerr << e.what() << '\n';
    return 1;
  }
}
