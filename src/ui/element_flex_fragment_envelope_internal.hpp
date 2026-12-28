#pragma once

#include "element_flex_fragment_page_internal.hpp"

namespace cgpui::flex_detail {

// Logical position of one page in the joined container decoration.
struct FragmentEnvelope {
  float offset = 0, size = 0, total = 0;
};

[[nodiscard]] FragmentEnvelope fragment_envelope(
    const FragmentPage&, const FlexFragmentFlow&, float box, std::size_t index);

} // namespace cgpui::flex_detail
