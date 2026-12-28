#pragma once

#include "cgpui/ui/element_ids.hpp"
#include "cgpui/ui/grid_css.hpp"

#include <memory>
#include <vector>

namespace cgpui {

class ElementTree;
namespace grid_detail { struct TreeRule; }

// Associate an owned Grid declaration block with an ElementTree node for
// computed-style queries. This does not change its native layout element.
// A failed write leaves the prior declarations intact.
[[nodiscard]] Result<void> set_grid_style(ElementTree& tree, ElementId id, GridCssRule rule);

// Live computed (not layout-resolved) values along the tree's style path.
// Capture initializes Grid style state only. An unmounted element or a
// destroyed tree yields the empty string, even when a numeric ID is reused.
class GridComputedStyle {
 public:
  GridComputedStyle(ElementTree& tree, ElementId id);
  [[nodiscard]] Result<std::string> value(std::string_view property) const;

 private:
  std::vector<std::weak_ptr<const grid_detail::TreeRule>> path_;
};

} // namespace cgpui
