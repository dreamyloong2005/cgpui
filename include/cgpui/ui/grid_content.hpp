#pragma once

#include "cgpui/core/error.hpp"
#include "cgpui/ui/element_core.hpp"

#include <functional>
#include <string>
#include <variant>
#include <vector>

namespace cgpui {

// CSS Grid §6: input in box-tree order, after display:contents expansion
// and display:none suppression. A string is direct text, not a styled item.
using GridContent = std::variant<std::string, AnyElement>;
using GridTextFactory = std::function<AnyElement(std::string)>;
enum class GridWhiteSpace { normal, pre };

// Coalesce adjacent text nodes under normal white-space processing.
// The default factory produces LabelElements. A host can supply its own
// text shaper; anonymous boxes always have automatic Grid placement.
// Existing element ownership and source order are preserved.
[[nodiscard]] Result<std::vector<AnyElement>> make_grid_items(
    std::vector<GridContent> content, const GridTextFactory& text_factory = {});

// In pre mode, forward the original joined text to the shaper. Whitespace-
// only sequences generate no items, regardless of the white-space mode.
[[nodiscard]] Result<std::vector<AnyElement>> make_grid_items(
    std::vector<GridContent> content, const GridTextFactory& text_factory, GridWhiteSpace mode);

} // namespace cgpui
