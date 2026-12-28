#include "element_grid_fragment_spans_internal.hpp"

#include <algorithm>

namespace cgpui::grid_detail {

// CSS Break §4.4 permits graphical slicing of a monolith as a last
// resort. In continuous media let it overflow its column instead when
// every item covering this oversized track is itself unbreakable.
// The next row resumes in the next available column, not after a chain
// of empty continuations. Never move a parallel breakable run with it.
void FragmentSpans::prepare_columns(const FragmentAxis& axis, const GridElement& root,
                                    const FragmentTracks& items) {
  if (axis.host != GridFragmentainer::column) return;
  auto first = items.size();
  for (auto i = items.size(); i-- > 0;) {
    const auto& row = items[i];
    if (i < first && !row.empty() && tracks.sizes[i] > axis.page &&
        std::ranges::all_of(row, [&](const FragmentItem& item) {
          return item.first == i && !item.inset && !item.grid && !item.nested &&
                 axis.extent(item.bounds) >= tracks.sizes[i] &&
                 root.children()[item.index]->flex_item().containment.contains_size(false);
        })) {
      if (monoliths.empty()) monoliths.resize(items.size());
      monoliths[i] = true;
    }
    for (const auto& item : row) first = std::min(first, item.first);
  }
}

bool FragmentSpans::overflows_column() const {
  return !monoliths.empty() && monoliths[starts.size()-1];
}

} // namespace cgpui::grid_detail
