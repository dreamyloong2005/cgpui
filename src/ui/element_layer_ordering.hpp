#pragma once

#include "cgpui/ui/element_core.hpp"

#include <memory>
#include <span>
#include <vector>

namespace cgpui {

[[nodiscard]] std::vector<const Element*> paint_ordered_children(
    std::span<const std::unique_ptr<Element>> children, const Element* owner = nullptr);
[[nodiscard]] std::vector<const Element*> hit_test_ordered_children(
    const std::vector<std::unique_ptr<Element>>& children, const Element* owner = nullptr);
[[nodiscard]] std::vector<Element*> event_ordered_children(
    std::vector<std::unique_ptr<Element>>& children, const Element* owner = nullptr);

} // namespace cgpui
