#include "cgpui/ui/grid_layout.hpp"

#include "grid_area_cells_internal.hpp"
#include "grid_css_serialize_internal.hpp"

namespace cgpui {
namespace {

bool captured(const GridUsedTracks& axis) {
  // A generated standalone axis has one line even when it has no tracks.
  return !axis.names.empty() || !axis.sizes.empty() || axis.subgrid || axis.stacking;
}

Result<std::string> shorthand(const GridLayout& layout, const GridTemplate& source, bool full) {
  // CSSOM getComputedStyle/getPropertyValue (CSSWG #11382) combines the
  // resolved longhands, not their authored track lists. Grid §7.2.6
  // switches both axes to used values when the box is generated.
  const bool used = captured(layout.rows) || captured(layout.columns);
  const auto rows = used ? layout.rows.resolved_css() : grid_css::track_text(source, false);
  const auto columns = used ? layout.columns.resolved_css() : grid_css::track_text(source, true);
  std::string css = "grid-template-rows:" + rows + ";grid-template-columns:" + columns +
                    ";grid-template-areas:";
  if (source.areas.empty()) css += "none";
  for (const auto& area : source.areas) css += " " + grid_css::area_row_text(area);
  if (full) css += ";" + grid_css::implicit_grid_css(source);
  // Reuse §7.4/§7.8 representability checks. The typed source already
  // passed its own profile; preserve Level 3 repeat syntax without a box.
  return grid_css_value(css, full ? "grid" : "grid-template", {.profile = GridCssProfile::lanes}, true);
}

} // namespace

Result<std::string> GridLayout::resolved_template_css(const GridTemplate& source) const {
  return shorthand(*this, source, false);
}

Result<std::string> GridLayout::resolved_grid_css(const GridTemplate& source) const {
  return shorthand(*this, source, true);
}

} // namespace cgpui
