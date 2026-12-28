#pragma once

#include "text_bidi_internal.hpp"

namespace cgpui::detail {

struct BidiShapeSpan {
  std::size_t byte_end;
  TextShapingDirection direction;
};

// Empty: no mirror-sensitive itemization needed. Otherwise the spans
// partition the whole string and can be intersected with font runs.
[[nodiscard]] std::vector<BidiShapeSpan> bidi_shape_spans(
    BidiParagraph paragraph, std::span<const TextGraphemeColumn> columns = {});

} // namespace cgpui::detail
