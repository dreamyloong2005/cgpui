#include "cgpui/ui/flex_css.hpp"

#include <iostream>
#include <stdexcept>

namespace {

using namespace cgpui;

void css(std::string_view source, std::string_view property, std::string_view expected,
         bool computed = false) {
  auto result = flex_css_value(source, property, {.em = 40, .container_width = 10}, computed);
  if (!result || *result != expected)
    throw std::runtime_error(std::string(source) + " -> [" +
        (result ? *result : result.error().message) + "] expected [" + std::string(expected) + "]");
}

void typed() {
  const auto style = parse_flex_style(
      "display: inline flex; flex-flow: wrap-reverse column-reverse; justify-content:safe flex-end;"
      "align-content:space-evenly; align-items: last baseline; gap:5% calc(20% + 8px);"
      "direction:rtl;writing-mode:sideways-lr").value();
  if (!style.inline_flex || style.direction != FlexFlow::column_reverse ||
      style.wrap != FlexWrap::wrap_reverse || style.justify_content != FlexAlign::flex_end ||
      !style.safe_justify || style.align_items != FlexAlign::last_baseline ||
      style.align_content != FlexAlign::space_evenly || style.row_gap_percent != 5 ||
      style.column_gap != 8 || style.column_gap_percent != 20 ||
      style.writing_mode != FlexWritingMode::sideways_lr || !style.rtl)
    throw std::runtime_error("typed container");
  GridCssContext inherited;
  inherited.inherited_text_orientation = GridTextOrientation::sideways;
  if (!parse_flex_style("", inherited)->sideways_text ||
      !parse_flex_style("text-orientation:sideways")->sideways_text ||
      parse_flex_style("text-orientation:upright", inherited)->sideways_text ||
      parse_flex_style("text-orientation:mixed", inherited)->sideways_text)
    throw std::runtime_error("sideways text is independent from sideways writing mode");
  const auto item = parse_flex_item(
      "order:-2;flex:fit-content(calc(33% - 1em)) .25 0;align-self:safe end;"
      "visibility:collapse; box-sizing:border-box; min-width:0").value();
  if (item.order != -2 || item.grow != .25F || item.shrink != 0 || !item.basis.function ||
      item.basis.kind != FlexBasisKind::fit_content || !item.basis.percentage ||
      item.basis.pixels != -16 || item.basis.percent != 33 ||
      !item.safe_self || item.align_self != FlexAlign::end || !item.collapsed ||
      !item.border_box || !item.zeros.min_width)
    throw std::runtime_error("typed item");
  if (!parse_flex_item("flex:1")->basis.percentage || parse_flex_item("flex:1 1 0")->basis.percentage)
    throw std::runtime_error("zero percentage is not a fixed zero");
  auto recovered = parse_flex_item("flex:2 0 auto;flex: 5px 3 4 1;order:7", {}, true).value();
  if (recovered.grow != 2 || recovered.shrink != 0 || recovered.order != 7 ||
      recovered.basis.kind != FlexBasisKind::automatic)
    throw std::runtime_error("partially accepted invalid shorthand");
}

void serializations() {
  css("display:flex; text-overflow:ELLIPSIS", "text-overflow", "ellipsis", true);
  css("text-overflow:clip", "text-overflow", "clip");
  css("", "text-overflow", "clip", true);
  if (parse_flex_style("text-overflow:hidden") || !parse_flex_style("display:flex;text-overflow:ellipsis"))
    throw std::runtime_error("text overflow keywords");
  css("flex: none; flex-grow:1.5", "flex", "1.5 0 auto");
  css("flex-grow:1!important;flex:2", "flex", "");
  css("flex-grow:1!important;flex:2", "flex", "1 1 0%", true);
  css("FLEX: AUTO 2 3", "flex", "2 3 auto");
  css("flex-basis: calc(10px - 1em)", "flex-basis", "0px", true);
  css("flex:1 1 calc(10px + 0%)", "flex", "1 1 calc(0% + 10px)");
  css("flex: calc(10 + (sign(20cqw - 10px) * 5))", "flex", "5 1 0%", true);
  css("order:2147483647", "order", "2147483647", true);
  css("flex-flow: row balance wrap", "flex-flow", "balance");
  css("-webkit-flex: inherit", "flex", "inherit");
  css("flex: var(--v)", "-webkit-flex", "var(--v)");
  if (flex_css_text("-webkit-flex-flow:inherit").value() != "flex-flow: inherit;")
    throw std::runtime_error("alias");
  for (auto invalid : {"flex:-1", "flex:1 2 calc(0)", "flex:1 50px 2", "flex:2 3 4",
                        "align-items:auto", "align-self:safe stretch", "flex-wrap:nowrap balance",
                        "flex-basis:-1em", "gap:-5px", "order:0.5", "flex-flow:wrap row balance"}) {
    if (parse_flex_item(invalid)) throw std::runtime_error(invalid);
  }
}

void computed() {
  css("flex-basis:calc(10% + 0px)", "flex-basis", "10%", true);
  css("flex:1 1 calc(30% + 1em - 40px)", "flex", "1 1 30%", true);
  css("flex-basis:calc(0% + 10px)", "flex-basis", "calc(0% + 10px)", true);
  const FlexCssRule list[]{{"display:block;display:flex inline-flex"}};
  if (parse_flex_style("display:flex inline-flex") || flex_computed_value(list, "display").value() != "block")
    throw std::runtime_error("invalid display should leave the list's earlier declaration in effect");
  FlexCssRule line[]{{"display:flex;flex-wrap:wrap"},
                     {.declarations="justify-content:space-around;visibility:hidden", .first_line=true}};
  if (flex_computed_value(line, "justify-content").value() != "normal" ||
      flex_computed_value(line, "visibility").value() != "visible" ||
      flex_computed_value(std::span(line).last(1), "justify-content"))
    throw std::runtime_error("a flex line is not a first formatted line");
  line[1].first_letter = true;
  if (flex_computed_value(line, "display")) throw std::runtime_error("ambiguous pseudo-element");
  for (auto display : {"table-row", "table-cell", "table-row-group", "table-caption", "inline-table"}) {
    const auto rule = std::string("display:") + display;
    const FlexCssRule generated[]{{"display:flex"}, {rule}};
    if (flex_computed_value(generated, "display").value() != (rule == "display:inline-table" ? "table" : "block") ||
        flex_computed_value(std::span(generated).last(1), "display").value() != display)
      throw std::runtime_error("blockify internal table displays only in item context");
  }
  const FlexCssRule overflow[]{{"display:flex;text-overflow:ellipsis"}, {"display:block"}};
  if (flex_computed_value(overflow, "text-overflow").value() != "clip")
    throw std::runtime_error("text-overflow is not inherited by a flex item");
  const FlexCssRule tree[]{{"display:flex;order:23;flex:20px"},
                           {"display:contents;order:inherit;flex:inherit"},
                           {"order:inherit;flex:inherit;flex:1 2 3;display:inline-flex"}};
  if (flex_computed_value(tree, "order").value() != "23" ||
      flex_computed_value(tree, "display").value() != "flex" ||
      flex_computed_value(tree, "min-width").value() != "auto" ||
      flex_computed_value(tree, "flex").value() != "1 1 20px")
    throw std::runtime_error("computed flex item cascade");
  FlexCssRule pseudo[]{{"display:flex;order:9"},
                       {"display:block;visibility:hidden;order:2", {}, true}};
  if (flex_computed_value(pseudo, "order").value() != "0" ||
      flex_computed_value(pseudo, "visibility").value() != "visible" ||
      flex_computed_value(std::span(pseudo).last(1), "order"))
    throw std::runtime_error("invalid first letter on a flex container");
  pseudo[0].declarations = "display:block";
  if (flex_computed_value(pseudo, "order").value() != "0" ||
      flex_computed_value(pseudo, "visibility").value() != "hidden")
    throw std::runtime_error("placement should not apply to a block's first letter");
}

} // namespace

int main() try {
  typed();
  serializations();
  computed();
} catch (const std::exception& error) {
  std::cerr << error.what() << '\n';
  return 1;
}
