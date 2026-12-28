#include "element_flex_fragment_envelope_internal.hpp"

#include <algorithm>
#include <vector>

namespace cgpui::flex_detail {

// Parallel columns consume the same page. A forced break may extend the
// joined background, but unfragmented overflow cannot extend a border box.
FragmentEnvelope fragment_envelope(
    const FragmentPage& page, const FlexFragmentFlow& flow, float box, std::size_t index) {
  std::vector<float> sizes(flow.page_count);
  FragmentEnvelope result;
  for (const auto& run : flow.runs) {
    for (std::size_t i = 0; i < run.fragments.size(); ++i) {
      const auto& part = run.fragments[i];
      const auto extent = page.length(part.clip);
      const auto offset = i ? 0 : run.first_offset;
      const auto sheet = run.first_page + i;
      const auto covered = run.nested ? extent : std::min(extent, box-part.block_offset);
      sizes[sheet] = std::max(sizes[sheet], offset + covered);
      if (sheet == index) result.size = std::max(result.size, offset + extent);
    }
  }
  for (std::size_t i = 0; i < sizes.size(); ++i) {
    if (i < index) result.offset += sizes[i];
    result.total += sizes[i];
  }
  return result;
}

} // namespace cgpui::flex_detail
