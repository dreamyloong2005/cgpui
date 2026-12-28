#include "element_flex_block_internal.hpp"
#include "cgpui/ui/flex_table.hpp"

#include <algorithm>
#include <cmath>

namespace cgpui::flex_detail {

std::optional<Content> table_content(Item& item, const Element* node, const Context& ctx,
                                     std::optional<float> fixed) {
  const auto* table = dynamic_cast<const FlexTableMeasurement*>(node);
  if (!table) return {};
  const auto [main, cross] = ctx.axes;
  const auto available = physical(main, item.main.preferred.value_or(indefinite), fixed.value_or(indefinite));
  const auto sizes = table->flex_table_metrics(available, ctx.input.scale);
  const auto apply = [&](Dimension& dim, Axis a) {
    dim.caption = std::max(0.f, extent(sizes.captions, a));
    dim.inset += dim.caption;
    // The table grid cannot shrink below its cells, even with min-width:0
    // or a maximum smaller than GRIDMIN (CSS Tables §3.9).
    dim.low = std::max(dim.low, extent(sizes.minimum, a));
    dim.high = std::max(dim.low, dim.high);
  };
  apply(item.main, main);
  apply(item.cross, cross);
  item.table_cross = extent(sizes.maximum, cross);
  return Content{extent(sizes.minimum, main), extent(sizes.maximum, main)};
}

} // namespace cgpui::flex_detail
