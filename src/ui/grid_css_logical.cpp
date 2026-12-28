#include "grid_css_logical_internal.hpp"

namespace cgpui::grid_css {

LogicalAxis logical_axis(const GridCssContext& context, bool line) {
  const auto mode = context.inherited_writing_mode;
  return {line == (mode == GridWritingMode::horizontal_tb),
          line ? grid_inline_reversed(mode, context.inherited_text_orientation, context.inherited_rtl)
               : grid_block_reversed(mode)};
}

void logical_limit(std::string_view name, Cursor& in, GridPlacement& item) {
  const auto prefix = name.starts_with("min-") || name.starts_with("max-") ? 4u : 0u;
  const auto axis = name.substr(prefix);
  if (axis != "inline-size" && axis != "block-size") in.fail("unknown logical grid item size");
  const bool width = logical_axis(in.context, axis == "inline-size").width;
  item_limit(std::string(name.substr(0, prefix)) + (width ? "width" : "height"), in, item);
}

// Logical and physical declarations write to the same physical slots
// during the ordinary priority/source-order pass. A later writing-mode
// declaration must not remap properties that were already cascaded.
void logical_edges(std::string_view name, Cursor& in, GridPlacement& item) {
  const bool inset = name.starts_with("inset-");
  const bool margin = name.starts_with("margin-");
  auto side = name;
  if (inset) side.remove_prefix(6);
  else if (margin) side.remove_prefix(7);
  else if (name.starts_with("padding-")) side.remove_prefix(8);
  const bool line = side == "inline" || side.starts_with("inline-");
  if (!line && side != "block" && !side.starts_with("block-")) {
    if (inset) in.fail("unknown logical inset");
    return item_edges(name, in, item);
  }

  side.remove_prefix(line ? 6 : 5);
  const auto [width, reverse] = logical_axis(in.context, line);
  auto& edges = margin ? item.margin : inset ? item.inset : item.padding;
  const auto apply = [&](bool end, std::optional<GridEdgeLength> value) {
    const bool high = end != reverse;
    auto& m = item.auto_margins;
    if (width) {
      (high ? edges.right : edges.left) = value;
      if (margin) (high ? m.right : m.left) = !value;
    } else {
      (high ? edges.bottom : edges.top) = value;
      if (margin) (high ? m.bottom : m.top) = !value;
    }
  };
  const auto first = edge_length(in, inset || margin);
  if (side.empty()) {
    apply(false, first);
    apply(true, in.empty() ? first : edge_length(in, inset || margin));
  } else if (side == "-start" || side == "-end") {
    apply(side == "-end", first);
  } else in.fail("unknown logical grid item edge");
}

} // namespace cgpui::grid_css
