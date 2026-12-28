#include "grid_css_internal.hpp"

namespace cgpui::grid_css {

// CSS Grid §6: these flow-layout properties do not affect the placement
// or alignment of a Grid item. Validate them without populating any
// GridPlacement fields; in particular vertical-align is not align-self.
void validate_item_flow(std::string_view name, Cursor& in) {
  if (name == "float" || name == "clear") {
    if (in.take("none") || in.take("left") || in.take("right") || in.take("inline-start") ||
        in.take("inline-end") || (name == "clear" && in.take("both"))) return;
    in.fail("expected a float or clear side");
  }
  if (name != "vertical-align") in.fail("unknown flow property");
  for (auto word : {"baseline", "sub", "super", "text-top", "text-bottom", "middle", "top", "bottom"})
    if (in.take(word)) return;
  if (!edge_length(in, true)) in.fail("expected a vertical alignment or baseline shift");
}

} // namespace cgpui::grid_css
