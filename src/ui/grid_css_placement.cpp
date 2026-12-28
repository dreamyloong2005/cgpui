#include "grid_css_internal.hpp"
#include "grid_css_baseline_internal.hpp"
#include "grid_css_integer_internal.hpp"
#include "grid_css_overflow_internal.hpp"
#include "grid_css_logical_internal.hpp"
#include "grid_css_units_internal.hpp"

#include <utility>

namespace cgpui::grid_css {
namespace {

Line line(Cursor& in) {
  if (in.take("auto")) return {};
  Line result;
  const bool first_span = in.take("span");
  if (!in.empty() && custom_ident(in.peek())) result.name = in.name();
  const bool computed = in.at(Kind::function);
  const bool numbered = computed || in.at(Kind::number);
  if (numbered) {
    const auto before = in.remaining();
    // §8.3 allows any nonzero occurrence. Keep the supported integer
    // even outside the layout interval: a span can reach back into it.
    result.number = clamped_integer(in);
    if (computed) result.expression = before.first(before.size() - in.remaining().size());
  }
  if (result.name.empty() && !in.empty() && custom_ident(in.peek())) result.name = in.name();
  if (!numbered && result.name.empty()) in.fail("missing grid line name or index");
  result.span = first_span || in.take("span");
  if (numbered && computed && result.span && result.number <= 0) result.number = 1;
  if (numbered && !result.number) in.fail("a grid line cannot be zero");
  if (result.span && result.number < 0) in.fail("a grid span must be positive");
  return result;
}

Line omitted(const Line& other) {
  return !other.number && !other.span ? other : Line{};
}

GridAxisPlacement axis(Line start, Line end) {
  if (start.span && end.span) end = {};
  GridAxisPlacement p;
  if (start.span || end.span) {
    auto& span = start.span ? start : end;
    p.span = span.number ? span.number : 1;
    p.span_name = std::move(span.name);
    p.explicit_span = true;
    p.span_start = start.span;
    span = {};
  }
  p.start = start.number;
  p.start_name = std::move(start.name);
  p.end = end.number;
  p.end_name = std::move(end.name);
  return p;
}

} // namespace

void item_property(std::string_view name, Cursor& in, Item& item) {
  if (name == "grid-area") {
    item.row_start = line(in);
    item.column_start = in.accept('/') ? line(in) : omitted(item.row_start);
    item.row_end = in.accept('/') ? line(in) : omitted(item.row_start);
    item.column_end = in.accept('/') ? line(in) : omitted(item.column_start);
  } else if (name == "grid-column" || name == "grid-row") {
    auto& start = name == "grid-column" ? item.column_start : item.row_start;
    auto& end = name == "grid-column" ? item.column_end : item.row_end;
    start = line(in);
    end = in.accept('/') ? line(in) : omitted(start);
  } else if (name == "grid-row-start") item.row_start = line(in);
  else if (name == "grid-row-end") item.row_end = line(in);
  else if (name == "grid-column-start") item.column_start = line(in);
  else if (name == "grid-column-end") item.column_end = line(in);
  else if (name == "order") item.placement.order = clamped_integer(in);
  else if (name.starts_with("overflow")) overflow_property(name, in, item.placement.overflow);
  else if (name == "z-index") {
    // Grid §6.5: zero establishes a stacking context, auto does not.
    if (in.take("auto")) item.placement.z_index.reset();
    else item.placement.z_index = clamped_integer(in);
  }
  else if (name == "align-content") {
    if (in.take("normal")) item.placement.content_baseline = GridContentBaseline::none;
    else {
      item.placement.content_baseline = baseline_position(in);
      if (item.placement.content_baseline == GridContentBaseline::none)
        in.fail("expected item content baseline");
    }
  }
  else if (name == "float" || name == "clear" || name == "vertical-align")
    validate_item_flow(name, in);
  else if (name == "width" || name == "height" || name == "min-width" || name == "min-height" ||
           name == "max-width" || name == "max-height") item_limit(name, in, item.placement);
  else if (name == "aspect-ratio") item.placement.aspect_ratio = ratio(in);
  else if (name == "direction" || name == "writing-mode" || name == "text-orientation")
    item_writing(name, in, item.placement);
  else if (name == "break-before") item.placement.breaks.before = fragmentation(in, false);
  else if (name == "break-after") item.placement.breaks.after = fragmentation(in, false);
  else if (name == "widows") item.placement.breaks.widows = line_limit(in);
  else if (name == "orphans") item.placement.breaks.orphans = line_limit(in);
  else if (name == "break-inside") {
    auto& b = item.placement.breaks;
    b.inside = fragmentation(in, true);
    b.avoid_inside = b.inside == GridBreak::avoid;
  }
  else if (name.ends_with("-size")) logical_limit(name, in, item.placement);
  else if (name.starts_with("margin") || name.starts_with("padding") || name.starts_with("inset") ||
           name == "left" || name == "right" || name == "top" || name == "bottom")
    logical_edges(name, in, item.placement);
  else alignment(name, in, item.placement);
}

GridPlacement resolve(Item item) {
  item.placement.column = axis(std::move(item.column_start), std::move(item.column_end));
  item.placement.row = axis(std::move(item.row_start), std::move(item.row_end));
  return std::move(item.placement);
}

} // namespace cgpui::grid_css
