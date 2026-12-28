#pragma once

#include "cgpui/ui/element_tree.hpp"

#include <optional>
#include <span>
#include <vector>

namespace cgpui::focus_detail {

std::vector<ElementId> ordered_ids(const ElementTree& tree);
std::optional<ElementId> next(std::span<const ElementId> ids,
                              std::optional<ElementId> current, bool reverse);

} // namespace cgpui::focus_detail
