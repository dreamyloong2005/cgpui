#include "cgpui/ui/grid_fragment_paint.hpp"
#include "cgpui/ui/paint.hpp"
#include "element_grid_fragment_walk_internal.hpp"
#include "element_grid_host_layers_internal.hpp"

#include <optional>
#include <typeinfo>
#include <vector>

namespace cgpui {
namespace grid_detail {
struct FragmentPaint {
  static void paint(const StyledElement& block, PaintList& list, const Rect& box) {
    block.paint_layers(list, &box);
  }
};
} // namespace grid_detail

Result<void> paint_grid_fragment_slice(const GridElement& root, const GridItemSlice& slice, PaintList& list) {
  const auto invalid = [] {
    return std::unexpected(Error{ErrorCode::invalid_argument, "Missing Grid fragment source"});
  };
  if (slice.child_index >= root.children().size()) return invalid();
  const auto* parent = &root;
  const auto* node = root.children()[slice.child_index].get();
  for (const auto index : slice.descendants) {
    const auto* block = dynamic_cast<const StyledElement*>(node);
    if (!block || index >= block->children().size()) return invalid();
    parent = dynamic_cast<const GridElement*>(node);
    node = block->children()[index].get();
  }
  if (!node || !node->layout_bounds()) return invalid();
  // Share the paint traversal's reentrant promotion filter. Do not
  // hide or move retained children, even for the duration of paint().
  std::optional<grid_detail::HostLayers> scope;
  if (const auto* block = dynamic_cast<const StyledElement*>(node); parent && block) {
    std::vector<grid_detail::HostLayers::Detached> detached;
    grid_detail::visit_fragment_exports(*parent, *block, [&](const auto& host, const Element& child, auto...) {
      detached.push_back({&host, &child});
    });
    if (!detached.empty()) scope.emplace(detached);
  }
  list.push_clip(slice.clip);
  struct Pop { PaintList& list; ~Pop() { list.pop_clip(); } } pop{list};
  if (!slice.decoration_box) node->paint(list);
  else if (typeid(*node) == typeid(StyledElement))
    grid_detail::FragmentPaint::paint(static_cast<const StyledElement&>(*node), list, *slice.decoration_box);
  else return invalid();
  return {};
}

} // namespace cgpui
