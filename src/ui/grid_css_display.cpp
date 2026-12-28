#include "grid_css_display_value_internal.hpp"
#include "grid_css_internal.hpp"
#include "cgpui/ui/grid_display.hpp"

namespace cgpui::grid_css {

void item_display_property(std::string_view name, Cursor& in, std::string& display) {
  if (equal(in.wide, "inherit") || equal(in.wide, "revert") || equal(in.wide, "revert-layer"))
    in.fail("grid item display needs a resolved cascade");
  if (name == "display") {
    display = parse_display_value(in, DisplayUse::grid_item);
  } else if (name == "float") {
    // A float is already blockified. It does not remove a grid item
    // from the grid formatting context or change the inner display.
    validate_item_flow(name, in);
  } else {
    in.fail("expected a display or float declaration");
  }
}

} // namespace cgpui::grid_css

namespace cgpui {
Result<std::string> grid_item_resolved_minimum(
    std::span<const std::string_view> path, GridCssRule item, std::string_view property) {
  if (path.size() < 2 || (!grid_css::equal(property, "min-width") &&
                          !grid_css::equal(property, "min-height")))
    return std::unexpected(Error{ErrorCode::invalid_argument, "expected Grid item minimum"});
  bool suppressed = false, grid = false;
  for (std::size_t i = 0; i < path.size(); ++i) {
    auto display = grid_item_display(path[i]);
    if (!display) return std::unexpected(display.error());
    const bool leaf = i + 1 == path.size();
    if (*display == "none" || (leaf && *display == "contents")) suppressed = true;
    if (!leaf && *display != "contents") grid = *display == "grid" || *display == "grid-lanes";
  }
  if (!suppressed && !grid)
    return std::unexpected(Error{ErrorCode::invalid_argument, "not a Grid item"});
  auto value = grid_css_value(item.declarations, property, item.context, true);
  if (value && suppressed && *value == "auto") return std::string("0px");
  return value;
}
} // namespace cgpui
