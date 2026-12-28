#include "cgpui/ui/element_builder_core.hpp"
#include "cgpui/ui/flex_css.hpp"

#include <cmath>
#include <stdexcept>

namespace {
using namespace cgpui;

void check(bool ok) {
  if (!ok) throw std::runtime_error("legacy CSS box assertion");
}

void parsing() {
  const auto legacy = parse_flex_style("display:-webkit-inline-box; flex-wrap:balance; -webkit-box-align:end;"
                                       "-webkit-box-orient:vertical; -webkit-box-direction:reverse").value();
  check(legacy.legacy_box && legacy.inline_flex && !legacy.balance && legacy.wrap == FlexWrap::nowrap);
  check(legacy.direction == FlexFlow::column_reverse && legacy.align_items == FlexAlign::flex_end);
  const auto normal = parse_flex_style("display:-webkit-box;display:flex;flex-wrap:balance;-webkit-box-align:end").value();
  check(!normal.legacy_box && normal.balance && normal.align_items != FlexAlign::flex_end);
  check(!parse_flex_item("-webkit-box-flex:-1") && !parse_flex_item("-webkit-box-ordinal-group:0"));
  check(!parse_flex_style("-webkit-box-align:safe center"));
  check(flex_css_value("display:-webkit-box;flex-wrap:balance", "flex-wrap").value() == "balance");
}

void alignment() {
  const auto child = parse_flex_item("align-self:safe center").value();
  for (bool old : {true, false}) {
    auto css = parse_flex_style(old ? "display:-webkit-box;-webkit-box-align:end" : "display:flex").value();
    auto root = div().css_flex(css).size(70, 52).child(div().size(30, 86).flex_item(child)).build();
    (void)root->layout({});
    const auto& item = *dynamic_cast<FlexElement&>(*root).children()[0];
    check(item.layout_bounds()->origin.y == (old ? -34.f : 0.f));
    check(item.flex_item().safe_self);
  }
}

void sizing() {
  const auto fixed = parse_flex_item("flex:1 1 0;-webkit-box-ordinal-group:2").value();
  const auto stretch = parse_flex_item("flex:none;-webkit-box-flex:1").value();
  for (float width : {50.f, 110.f}) {
    auto css = parse_flex_style("display:-webkit-box;flex-wrap:balance").value();
    auto root = div().css_flex(css).size(width, 10)
        .child(div().size(20, 10).flex_item(fixed)).child(div().size(40, 10).flex_item(stretch)).build();
    (void)root->layout({});
    const auto& children = dynamic_cast<FlexElement&>(*root).children();
    const auto a = children[0]->layout_bounds().value(), b = children[1]->layout_bounds().value();
    check(a.size.width == 20 && a.origin.x == width - 20 && b.origin.x == 0 && b.size.width == width - 20);
  }
}
} // namespace

int main() {
  parsing();
  alignment();
  sizing();
}
