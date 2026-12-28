#include "element_grid_fragment_items_internal.hpp"
#include "element_grid_layout_internal.hpp"

#include <unordered_map>

namespace cgpui::grid_detail {
namespace {
Error invalid(const char* reason) { return {ErrorCode::invalid_argument, reason}; }
} // namespace

Result<FragmentTracks> collect_fragment_items(const GridElement& root, const FragmentSources& sources) {
  std::unordered_map<const Element*, std::size_t> ids;
  for (const auto& child : root.children()) {
    if (!child || child->position() == Position::fixed)
      return std::unexpected(invalid("Fixed positioning needs a page host"));
    ids.emplace(child.get(), ids.size());
  }
  FragmentTracks tracks(sources.growable.size());
  const bool opaque = root.grid_template().containment.contains_size(false);
  for (const auto& item : sources.items) {
    const auto range = item.range;
    const auto bounds = item.element->layout_bounds();
    if (!bounds || range.span < 1 || range.start < 0 || static_cast<std::size_t>(range.end()) > tracks.size())
      return std::unexpected(invalid("Fragment item must be inside the fragmentation tracks"));
    const auto* grid = dynamic_cast<const GridElement*>(item.element);
    if (!opaque && !grid && dynamic_cast<const GridElement*>(unwrap(item.element)))
      return std::unexpected(invalid("Wrapped Grid is not a direct fragment source"));
    const auto entry = sources.nested.find(item.element);
    const auto* nested = !opaque && entry != sources.nested.end() && !entry->second.layout.monolithic
        ? &entry->second : nullptr;
    if (opaque || (entry != sources.nested.end() && !nested)) grid = nullptr;
    if (grid) {
      if (entry == sources.nested.end() || grid->grid_template().lanes)
        return std::unexpected(invalid("Missing nested Grid fragment source"));
      for (const auto& child : grid->children()) {
        if (!child || child->position() == Position::fixed)
          return std::unexpected(invalid("Fixed positioning needs a page host"));
        if (child->position() == Position::absolute) continue;
        if (const auto* inner = dynamic_cast<const GridElement*>(unwrap(child.get()));
            inner && !entry->second.nested.contains(inner))
          return std::unexpected(invalid("Missing descendant Grid fragment source"));
      }
    }
    const auto id = ids.find(item.element);
    if (id == ids.end()) return std::unexpected(invalid("Fragment item must be a direct child"));
    tracks[range.end()-1].push_back({id->second, static_cast<std::size_t>(range.start),
                                     *bounds, grid, nested,
                                     item.size, item.inset, item.shift});
  }
  return tracks;
}

} // namespace cgpui::grid_detail
