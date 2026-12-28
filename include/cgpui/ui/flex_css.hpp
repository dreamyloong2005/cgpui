#pragma once

#include "cgpui/core/error.hpp"
#include "cgpui/ui/flex_style.hpp"
#include "cgpui/ui/grid_css_context.hpp"

#include <span>
#include <string>
#include <string_view>
#include <vector>

namespace cgpui {

// Flex declarations use the same CSS units and font metrics as Grid. By
// default report invalid declarations. For style sheets, recover=true
// discards malformed and unsupported declarations without partial updates.
[[nodiscard]] Result<FlexStyle> parse_flex_style(std::string_view declarations,
                                                GridCssContext context = {}, bool recover = false);
[[nodiscard]] Result<FlexItem> parse_flex_item(std::string_view declarations,
                                              GridCssContext context = {}, bool recover = false);

// Specified shorthand getters return "" if the longhands cannot be combined.
// Computed getters resolve units, not used (laid-out) lengths.
[[nodiscard]] Result<std::string> flex_css_value(std::string_view declarations,
                                                 std::string_view property,
                                                 GridCssContext context = {},
                                                 bool computed = false);
[[nodiscard]] Result<std::string> flex_css_text(std::string_view declarations,
                                                GridCssContext context = {});
[[nodiscard]] Result<std::vector<std::string>> flex_css_longhands(
    std::string_view declarations, GridCssContext context = {});

struct FlexCssRule {
  std::string_view declarations;
  GridCssContext context{};
  // A pseudo-element must be the final rule, after its originating element.
  bool first_letter = false;
  bool first_line = false;
};

// One rule per ancestor, ending with the queried element. As in CSSOM,
// invalid individual declarations are ignored in this cascaded query.
[[nodiscard]] Result<std::string> flex_computed_value(std::span<const FlexCssRule> root_to_leaf,
                                                      std::string_view property);

} // namespace cgpui
