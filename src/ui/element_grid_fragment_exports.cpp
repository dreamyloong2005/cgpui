#include "element_grid_fragment_absolute_internal.hpp"
#include "element_grid_fragment_walk_internal.hpp"
#include "element_grid_position_internal.hpp"

namespace cgpui::grid_detail {

void capture_anchors(const GridElement& root, FragmentSources& sources, const Spec& spec,
                     const Axis& axis, int before) {
  const auto& definition = sources.columns ? spec.columns : spec.rows;
  for (std::size_t i = 0; i < root.children().size(); ++i) {
    const auto& item = root.children()[i];
    if (!item) continue;
    const auto capture = [&](const Element& child, std::span<const std::size_t> path) {
      const auto& p = child.grid_placement();
      const auto lines = p.external_containing_block ? PositionedLines{} :
          positioned_lines(sources.columns ? p.column : p.row, p.area, definition,
                           static_cast<int>(axis.sizing.size()), before, axis.sizing);
      sources.anchors.push_back({i, lines.from, lines.to, &child, {path.begin(), path.end()}});
    };
    if (item->position() == Position::absolute) {
      capture(*item, {});
    } else if (const auto* block = dynamic_cast<const StyledElement*>(item.get())) {
      visit_fragment_exports(root, *block, [&](const auto& host, const Element& child, auto path,
                                               const Element* previous, bool rtl) {
        capture(child, path);
        auto& anchor = sources.anchors.back();
        anchor.block = &host;
        anchor.previous = previous;
        anchor.rtl = rtl;
      });
    }
  }
}

} // namespace cgpui::grid_detail
