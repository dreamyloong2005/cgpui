#include "element_grid_subgrid_internal.hpp"

#include <algorithm>

namespace cgpui::grid_detail {
namespace {

void name_edges(AxisSpec& axis, Range range, const std::string& name) {
  if (!range.definite()) return;
  // Keep explicit names distinct, including explicit names whose text
  // happens to be identical to an area-generated line name.
  if (axis.explicit_name_counts.empty()) {
    for (const auto& line : axis.names) axis.explicit_name_counts.push_back(line.size());
  }
  axis.names[range.start].push_back(name + "-start");
  axis.names[range.end()].push_back(name + "-end");
}

Range clipped(Range area, const SharedAxis& from) {
  if (!area.definite() || !from.range.definite()) return {};
  const int start = std::max(area.start + from.before, from.range.start);
  const int end = std::min(area.end() + from.before, from.range.end());
  if (end <= start) return {};
  return {from.reverse ? from.range.end() - end : start - from.range.start, end - start};
}

} // namespace

void register_area(Spec& spec, GridArea area) {
  name_edges(spec.columns, area.columns, area.name);
  name_edges(spec.rows, area.rows, area.name);
  spec.areas.push_back(std::move(area));
}

void inherit_areas(Spec& spec, const ParentTracks& parent) {
  if (!spec.columns.inherited && !spec.rows.inherited) return;
  const auto columns = shared_axis(parent, true);
  const auto rows = shared_axis(parent, false);
  const bool parallel = spec.horizontal == parent.spec->horizontal;
  for (const auto& area : parent.spec->areas) {
    const auto x = clipped(parallel ? area.columns : area.rows, columns);
    const auto y = clipped(parallel ? area.rows : area.columns, rows);
    // §9: each subgridded axis inherits its own line names. The other
    // axis can be standalone, outside the area, or not yet positioned.
    if ((!spec.columns.inherited || !x.definite()) &&
        (!spec.rows.inherited || !y.definite())) continue;
    register_area(spec, {area.name, spec.columns.inherited ? x : Range{},
                         spec.rows.inherited ? y : Range{}});
  }
}

void inherit_names(AxisSpec& axis, const SharedAxis& from, const GridLineNames& names,
                   std::span<const GridRepeat> repeats) {
  axis.names.resize(axis.count() + 1);
  axis.inherited_name_counts.resize(axis.names.size());
  for (int i = 0; i <= axis.count(); ++i) {
    const int k = (from.reverse ? from.range.end() - i : from.range.start + i) -
                  from.before;
    if (k < 0 || k > from.spec.count()) continue;
    const auto& source = from.spec.names[k];
    const auto& counts = from.spec.explicit_name_counts;
    const auto n = counts.empty() ? source.size() : counts[k];
    axis.names[i].assign(source.begin(), source.begin() + n);
    axis.inherited_name_counts[i] = n;
  }
  append_subgrid_names(axis.names, names, repeats);
}

} // namespace cgpui::grid_detail
