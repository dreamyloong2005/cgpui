#include "grid_css_serialize_internal.hpp"
#include "grid_math_internal.hpp"

#include <cmath>

namespace cgpui::grid_css {

std::optional<GridEdgeLength> edge_length(Cursor& in, bool allow_signed) {
  if (allow_signed && in.take("auto")) return {};
  if (allow_signed && in.peek().value < 0) {
    if (in.at(Kind::percent)) return GridEdgeLength{0, in.next().value};
    if (!in.at(Kind::dimension)) in.fail("invalid negative edge");
    const auto factor = px_per_unit(in);
    const auto pixels = factor * in.next().value;
    if (!std::isfinite(pixels)) in.fail("nonfinite edge");
    return GridEdgeLength{pixels};
  }
  const auto size = in.at(Kind::function) ? math_length(in, allow_signed) : length(in);
  if (size.kind == Track::Kind::percentage)
    return GridEdgeLength{size.offset, size.value, size.calculation};
  return GridEdgeLength{size.value};
}

using Length = std::optional<GridEdgeLength>;

void item_edges(std::string_view name, Cursor& in, GridPlacement& item) {
  const bool margin = name.starts_with("margin");
  const bool padding = name.starts_with("padding");
  auto side = name == "inset" ? std::string_view{} : name;
  if (margin || padding) {
    side.remove_prefix(margin ? 6 : 7);
    if (!side.empty()) {
      if (!side.starts_with('-') || side.size() == 1) in.fail("invalid edge name");
      side.remove_prefix(1);
    }
  }
  auto& edges = margin ? item.margin : padding ? item.padding : item.inset;
  GridEdgeFlags unused;
  auto& automatic = margin ? item.auto_margins : unused;
  auto apply = [](Length& target, bool& flag, Length value) {
    target = value;
    flag = !value;
  };
  const auto top = edge_length(in, !padding);
  if (side.empty()) {
    const auto right = in.empty() ? top : edge_length(in, !padding);
    const auto bottom = in.empty() ? top : edge_length(in, !padding);
    const auto left = in.empty() ? right : edge_length(in, !padding);
    apply(edges.top, automatic.top, top);
    apply(edges.right, automatic.right, right);
    apply(edges.bottom, automatic.bottom, bottom);
    apply(edges.left, automatic.left, left);
  } else if (side == "top") apply(edges.top, automatic.top, top);
  else if (side == "right") apply(edges.right, automatic.right, top);
  else if (side == "bottom") apply(edges.bottom, automatic.bottom, top);
  else if (side == "left") apply(edges.left, automatic.left, top);
  else in.fail("unknown grid item edge");
}

std::string edge_text(const GridPlacement& p) {
  std::string out;
  const auto append = [&](auto key, const Length& value, bool automatic = false) {
    if (!value && !automatic) return;
    out += std::string(" ") + key + ": ";
    if (automatic) out += "auto";
    else if (value->calculation) out += value->calculation.css();
    else if (value->percent && !value->pixels) out += number(value->percent) + "%";
    else if (value->percent) out += size_text(Track::percent(value->percent, value->pixels));
    else out += number(value->pixels) + "px";
    out += ";";
  };
  const auto& m = p.auto_margins;
  append("margin-top", p.margin.top, m.top);
  append("margin-right", p.margin.right, m.right);
  append("margin-bottom", p.margin.bottom, m.bottom);
  append("margin-left", p.margin.left, m.left);
  append("padding-top", p.padding.top);
  append("padding-right", p.padding.right);
  append("padding-bottom", p.padding.bottom);
  append("padding-left", p.padding.left);
  append("top", p.inset.top);
  append("right", p.inset.right);
  append("bottom", p.inset.bottom);
  append("left", p.inset.left);
  return out;
}

} // namespace cgpui::grid_css
