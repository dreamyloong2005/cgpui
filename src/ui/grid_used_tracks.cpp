#include "cgpui/ui/grid_used_tracks.hpp"

#include "grid_css_serialize_internal.hpp"

namespace cgpui {

std::string GridUsedTracks::resolved_css() const {
  if (stacking || (!subgrid && sizes.empty())) return "none";
  std::string output = subgrid ? "subgrid" : "";
  for (std::size_t i = 0; i <= sizes.size(); ++i) {
    // Grid §7.2.6: subgrids always expose every line, including trailing
    // empty sets, but never the adopted track sizes or parent names.
    if (subgrid || (i < names.size() && !names[i].empty())) {
      if (!output.empty()) output += ' ';
      output += i < names.size() ? grid_css::line_names_text(names[i]) : "[]";
    }
    if (i < sizes.size() && !subgrid) {
      if (!output.empty()) output += ' ';
      output += grid_css::size_text(GridTrack::px(sizes[i]));
    }
  }
  return output;
}

} // namespace cgpui
