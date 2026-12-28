#include "flex_css_internal.hpp"

#include <charconv>

namespace cgpui {
namespace {

template <class T>
T numeric(std::string_view text) {
  T result{};
  auto value = std::from_chars(text.data(), text.data() + text.size(), result);
  if (value.ec != std::errc{} || value.ptr != text.data() + text.size())
    throw flex_css::Failure{0, "invalid computed number"};
  return result;
}

void gap(const std::string& text, float& pixels, float& percent, GridCalculation& calculation) {
  if (text == "normal") return;
  const auto length = flex_css::read_basis(text);
  pixels = length.pixels;
  percent = length.percent;
  calculation = length.calculation;
}

FlexWritingMode mode_for(std::string_view value) {
  using W = FlexWritingMode;
  if (value == "vertical-rl") return W::vertical_rl;
  if (value == "vertical-lr") return W::vertical_lr;
  if (value == "sideways-rl") return W::sideways_rl;
  if (value == "sideways-lr") return W::sideways_lr;
  return W::horizontal_tb;
}

} // namespace

Result<FlexStyle> parse_flex_style(std::string_view text, GridCssContext context, bool recover) {
  using namespace flex_css;
  auto block = parse(text, context, true, nullptr, recover);
  if (!block) return std::unexpected(std::move(block.error()));
  try {
    FlexStyle out;
    const auto d = block->get(direction);
    if (d == "column") out.direction = FlexFlow::column;
    if (d == "row-reverse") out.direction = FlexFlow::row_reverse;
    if (d == "column-reverse") out.direction = FlexFlow::column_reverse;
    const auto w = block->get(wrap);
    if (w == "wrap" || w == "balance") out.wrap = FlexWrap::wrap;
    if (w.starts_with("wrap-reverse")) out.wrap = FlexWrap::wrap_reverse;
    out.balance = w.ends_with("balance");
    out.line_count = numeric<int>(block->get(line_count));
    gap(block->get(row_gap), out.row_gap, out.row_gap_percent, out.row_gap_calculation);
    gap(block->get(column_gap), out.column_gap, out.column_gap_percent, out.column_gap_calculation);
    out.justify_content = read_alignment(block->get(justify_content), out.safe_justify);
    out.align_content = read_alignment(block->get(align_content), out.safe_content);
    out.align_items = read_alignment(block->get(align_items), out.safe_items);
    out.inline_flex = block->get(display) == "inline-flex";
    out.writing_mode = mode_for(block->get(writing_mode));
    out.rtl = block->get(bidi) == "rtl";
    out.upright = block->get(text_orientation) == "upright";
    out.sideways_text = block->get(text_orientation) == "sideways";
    legacy_style(*block, out);
    return out;
  } catch (const Failure& error) {
    return std::unexpected(invalid(error));
  }
}

Result<FlexItem> parse_flex_item(std::string_view text, GridCssContext context, bool recover) {
  using namespace flex_css;
  auto block = parse(text, context, true, nullptr, recover);
  if (!block) return std::unexpected(std::move(block.error()));
  try {
    FlexItem out;
    out.grow = numeric<float>(block->get(grow));
    out.shrink = numeric<float>(block->get(shrink));
    out.basis = read_basis(block->get(basis));
    out.order = numeric<int>(block->get(order));
    out.box_flex = numeric<float>(block->get(box_flex));
    out.box_ordinal_group = numeric<int>(block->get(box_ordinal_group));
    out.align_self = read_alignment(block->get(align_self), out.safe_self);
    out.collapsed = block->get(visibility) == "collapse";
    out.border_box = block->get(box_sizing) == "border-box";
    out.zeros.min_width = block->get(min_width) == "0px";
    out.zeros.min_height = block->get(min_height) == "0px";
    out.min_width_max_content = block->get(min_width) == "max-content";
    out.min_height_max_content = block->get(min_height) == "max-content";
    out.float_left = block->get(floating) == "left";
    out.float_right = block->get(floating) == "right";
    return out;
  } catch (const Failure& error) {
    return std::unexpected(invalid(error));
  }
}

} // namespace cgpui
