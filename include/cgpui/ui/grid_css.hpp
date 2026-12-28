#pragma once

#include "cgpui/core/error.hpp"
#include "cgpui/ui/grid_css_context.hpp"
#include "cgpui/ui/grid_template.hpp"

#include <span>
#include <string>
#include <string_view>

namespace cgpui {

// Parse declarations in priority/source order, reporting errors in UTF-8 bytes.
[[nodiscard]] Result<GridTemplate> parse_grid_template(std::string_view declarations,
                                                       GridCssContext context = {});
[[nodiscard]] Result<GridPlacement> parse_grid_placement(std::string_view declarations,
                                                         GridCssContext context = {});

// Empty means absent or not expressible as a shorthand. Computed mode
// resolves units without performing layout or expanding tracks.
[[nodiscard]] Result<std::string> grid_css_value(std::string_view declarations,
                                                 std::string_view property,
                                                 GridCssContext context = {},
                                                 bool computed = false);

struct GridCssRule {
  std::string_view declarations;
  GridCssContext context{};
};
// One declaration block per ancestor, ending with the element itself.
[[nodiscard]] Result<std::string> grid_computed_value(std::span<const GridCssRule> root_to_leaf,
                                                      std::string_view property);

// Serialize a supported declaration block, preserving priorities and
// composing longhands into the shortest applicable Grid shorthands.
[[nodiscard]] Result<std::string> grid_css_text(std::string_view declarations,
                                                GridCssContext context = {});

// Canonical declarations for the supported specified values. These are
// not CSSOM resolved values: sizes are not replaced by used track widths.
[[nodiscard]] std::string serialize_grid_css(const GridTemplate& grid);
[[nodiscard]] std::string serialize_grid_css(const GridPlacement& placement);

} // namespace cgpui
