#include "grid_css_internal.hpp"
#include "grid_css_serialize_internal.hpp"

namespace cgpui::grid_css {

void container_size(std::string_view name, Cursor& in, GridTemplate& grid) {
  const bool minimum = name.starts_with("min-");
  const bool maximum = name.starts_with("max-");
  if (minimum || maximum) name.remove_prefix(4);
  if (name != "inline-size" && name != "block-size") in.fail("unknown grid container size");
  const bool columns = name == "inline-size";
  auto& limits = columns ? grid.inline_limits : grid.block_limits;
  auto& mode = minimum ? limits.minimum : maximum ? limits.maximum
                      : columns ? grid.inline_sizing : grid.block_sizing;
  if (in.take(maximum ? "none" : "auto")) mode = GridSizing::automatic;
  else if (in.take("min-content")) mode = GridSizing::min_content;
  else if (in.take("max-content")) mode = GridSizing::max_content;
  else if (in.take("fit-content")) mode = GridSizing::fit_content;
  else if (in.take("stretch")) mode = GridSizing::stretch;
  else in.fail("expected an intrinsic, stretch or initial size");
}

std::string container_sizes_text(const GridTemplate& g) {
  std::string text;
  if (g.lanes && g.lanes->display != GridLaneDisplay::unspecified)
    text += g.lanes->display == GridLaneDisplay::inline_level
        ? " display: inline-grid-lanes;" : " display: grid-lanes;";
  else if (g.inline_sizing == GridInlineSizing::inline_grid) text += " display: inline-grid;";
  const auto size = [&](GridSizing mode, const char* prefix) {
    if (mode == GridSizing::min_content) text.append(prefix).append("min-content;");
    if (mode == GridSizing::max_content) text.append(prefix).append("max-content;");
    if (mode == GridSizing::fit_content) text.append(prefix).append("fit-content;");
    if (mode == GridSizing::stretch) text.append(prefix).append("stretch;");
  };
  size(g.inline_sizing, " inline-size: ");
  size(g.block_sizing, " block-size: ");
  size(g.inline_limits.minimum, " min-inline-size: ");
  size(g.inline_limits.maximum, " max-inline-size: ");
  size(g.block_limits.minimum, " min-block-size: ");
  size(g.block_limits.maximum, " max-block-size: ");
  return text;
}

} // namespace cgpui::grid_css
