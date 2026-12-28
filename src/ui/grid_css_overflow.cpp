#include "grid_css_overflow_internal.hpp"
#include "grid_css_value_internal.hpp"

namespace cgpui::grid_css {
namespace {

using Mode = GridOverflow;

constexpr std::pair<std::string_view, Mode> keywords[] = {
    {"visible", Mode::visible}, {"clip", Mode::clip}, {"hidden", Mode::hidden},
    {"scroll", Mode::scroll}, {"auto", Mode::automatic}, {"overlay", Mode::automatic}
};

std::string keyword(Mode value) {
  for (const auto& [word, mode] : keywords) if (value == mode) return std::string(word);
  return "visible";
}

Mode next(Cursor& in) {
  for (const auto& [word, mode] : keywords) if (in.take(word)) return mode;
  in.fail("expected an overflow keyword");
}

} // namespace

void overflow_property(std::string_view name, Cursor& in, std::optional<GridOverflowAxes>& axes) {
  if (!axes) axes.emplace();
  const auto first = next(in);
  const bool horizontal = in.context.inherited_writing_mode == GridWritingMode::horizontal_tb;
  if (name == "overflow") *axes = {first, in.empty() ? first : next(in)};
  else if (name == "overflow-x") axes->x = first;
  else if (name == "overflow-y") axes->y = first;
  else if (name == "overflow-inline" || name == "overflow-block")
    ((name == "overflow-inline") == horizontal ? axes->x : axes->y) = first;
  else in.fail("unknown overflow declaration");
}

void overflow_values(Cursor& in, Values& out, const Fields& fields) {
  auto first = keyword(next(in));
  out.set(fields.front(), in, first);
  if (fields.size() == 2) out.set(overflow_y, in, in.empty() ? first : keyword(next(in)));
}

void compute_overflow(Values& out, bool horizontal) {
  // Logical aliases already refer to their winning physical longhands.
  // Record even an initially absent axis when its computed value changes:
  // a descendant can explicitly inherit it without inheriting the other.
  const auto mode = [&](Field field) {
    const auto& value = out.get(field);
    for (const auto& [word, mode] : keywords) if (word == value) return mode;
    return Mode::visible;
  };
  const GridOverflowAxes specified{mode(overflow_x), mode(overflow_y)};
  const auto result = specified.computed();
  const auto set = [&](Field physical, Field logical, Mode value) {
    auto& target = out.fields[physical];
    target.assigned = true;
    target.text = keyword(value);
    out.fields[logical] = target;
  };
  set(overflow_x, horizontal ? overflow_inline : overflow_block, result.x);
  set(overflow_y, horizontal ? overflow_block : overflow_inline, result.y);
}

std::string overflow_text(std::optional<GridOverflowAxes> axes) {
  if (!axes) return {};
  std::string value = keyword(axes->x);
  if (axes->x != axes->y) value += " " + keyword(axes->y);
  return " overflow: " + value + ";";
}

} // namespace cgpui::grid_css
