#include "grid_css_value_internal.hpp"
#include "grid_css_logical_internal.hpp"
#include "grid_css_writing_mode_internal.hpp"

namespace cgpui::grid_css {
namespace {

struct EdgeGroup {
  Field top, right, bottom, left;
  Field inline_start, inline_end, block_start, block_end;
};

constexpr EdgeGroup groups[] = {
    {margin_top, margin_right, margin_bottom, margin_left,
     margin_inline_start, margin_inline_end, margin_block_start, margin_block_end},
    {inset_top, inset_right, inset_bottom, inset_left,
     inset_inline_start, inset_inline_end, inset_block_start, inset_block_end},
    {padding_top, padding_right, padding_bottom, padding_left,
     padding_inline_start, padding_inline_end, padding_block_start, padding_block_end}
};

} // namespace

// CSS Logical §4: retain independent specified names; computed aliases
// share the winning declaration. Explicit inherit has already fetched
// the parent's same-named value using the parent's own writing mode.
void resolve_logical_values(Values& v, const GridCssContext& context) {
  const auto mode = context.inherited_writing_mode;
  auto& writing = v.fields[writing_mode];
  writing.assigned = true;
  writing.text = writing_mode_name(mode);
  const auto orientation = context.inherited_text_orientation;
  auto& text = v.fields[text_orientation];
  text.assigned = true;
  text.text = orientation == GridTextOrientation::upright ? "upright" :
              orientation == GridTextOrientation::sideways ? "sideways" : "mixed";
  auto& direction = v.fields[text_direction];
  direction.assigned = true;
  direction.text = context.inherited_rtl ? "rtl" : "ltr";

  const auto share = [&](Field logical, Field physical) {
    auto& a = v.fields[logical];
    auto& b = v.fields[physical];
    if (!a.assigned && !b.assigned) return;
    if (!b.assigned || (a.assigned && (a.important != b.important ? a.important : a.order > b.order)))
      b = a;
    else a = b;
  };
  for (const bool line : {true, false}) {
    const auto [width, reverse] = logical_axis(context, line);
    share(line ? inline_size : block_size, width ? item_width : item_height);
    share(line ? overflow_inline : overflow_block, width ? overflow_x : overflow_y);
    share(line ? min_inline_size : min_block_size, width ? min_width : min_height);
    share(line ? max_inline_size : max_block_size, width ? max_width : max_height);
    for (const auto& g : groups) {
      const Field low = width ? g.left : g.top;
      const Field high = width ? g.right : g.bottom;
      share(line ? g.inline_start : g.block_start, reverse ? high : low);
      share(line ? g.inline_end : g.block_end, reverse ? low : high);
    }
  }
  compute_overflow(v, mode == GridWritingMode::horizontal_tb);
}

// Recombining longhands across an intervening declaration of the
// opposite mapping could change which side wins after reparsing cssText.
bool crosses_logical_mapping(const Values& v, const Fields& fields) {
  if (fields.size() < 2 || fields.front() < margin_top) return false;
  auto start = v.fields[fields.front()].order;
  auto end = start;
  for (Field f : fields) {
    const auto order = v.fields[f].order;
    if (order < start) start = order;
    if (order > end) end = order;
  }
  if (fields.front() == overflow_x) {
    for (Field f : {overflow_inline, overflow_block})
      if (v.fields[f].assigned && v.fields[f].order > start && v.fields[f].order < end) return true;
    return false;
  }
  for (const auto& g : groups) {
    if (fields.front() < g.top || fields.front() > g.block_end) continue;
    const bool physical = fields.front() == g.top;
    for (int i = physical ? g.inline_start : g.top; i <= (physical ? g.block_end : g.left); ++i) {
      const auto& p = v.fields[i];
      if (p.assigned && p.order > start && p.order < end) return true;
    }
  }
  return false;
}

} // namespace cgpui::grid_css
