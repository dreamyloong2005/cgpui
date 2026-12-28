#include "flex_css_internal.hpp"

namespace cgpui::flex_css {
namespace {

std::string keyword(Cursor& in, std::initializer_list<std::string_view> values) {
  for (const auto value : values)
    if (in.take(value)) return std::string(value);
  in.fail("invalid legacy box property");
}

FlexAlign alignment_for(const std::string& value) {
  if (value == "start") return FlexAlign::flex_start;
  if (value == "end") return FlexAlign::flex_end;
  if (value == "justify") return FlexAlign::space_between;
  if (value == "baseline") return FlexAlign::baseline;
  if (value == "center") return FlexAlign::center;
  return FlexAlign::stretch;
}

} // namespace

void legacy_property(Field field, Cursor& in, Block& out) {
  switch (field) {
    case box_align: return out.set(field, in, keyword(in, {"start", "end", "center", "baseline", "stretch"}));
    case box_pack: return out.set(field, in, keyword(in, {"start", "end", "center", "justify"}));
    case box_orient: return out.set(field, in, keyword(in, {"horizontal", "vertical", "inline-axis", "block-axis"}));
    case box_direction: return out.set(field, in, keyword(in, {"normal", "reverse"}));
    case box_ordinal_group: {
      const auto n = in.integer();
      if (n < 1) in.fail("expected a positive ordinal group");
      return out.set(field, in, std::to_string(n));
    }
    case box_flex: {
      if (!in.at(Kind::number) || in.peek().value < 0) in.fail("expected non-negative box flexibility");
      return out.set(field, in, number(in.next().value));
    }
    default: in.fail("unknown legacy property");
  }
}

// Keep the specified/computed modern declarations intact. The 2009
// flexible box model uses box-orient, box-direction, box-align and box-pack
// instead of flex-flow, multi-line balancing and the modern alignment rules.
void legacy_style(const Block& block, FlexStyle& style) {
  const auto mode = block.get(display);
  if (mode != "-webkit-box" && mode != "-webkit-inline-box") return;
  style.legacy_box = true;
  style.inline_flex = mode == "-webkit-inline-box";
  const auto orient = block.get(box_orient);
  const bool column = orient == "vertical" || orient == "block-axis";
  const bool reverse = block.get(box_direction) == "reverse";
  style.direction = column ? (reverse ? FlexFlow::column_reverse : FlexFlow::column)
                           : (reverse ? FlexFlow::row_reverse : FlexFlow::row);
  style.wrap = FlexWrap::nowrap;
  style.balance = false;
  style.line_count = 1;
  style.align_items = alignment_for(block.get(box_align));
  style.justify_content = alignment_for(block.get(box_pack));
  style.align_content = FlexAlign::normal;
  style.safe_items = style.safe_justify = style.safe_content = false;
}

} // namespace cgpui::flex_css
