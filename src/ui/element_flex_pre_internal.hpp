#pragma once

#include "cgpui/ui/element_text_nodes.hpp"

namespace cgpui::flex_detail {

// CSS Text: the same hard lines and tab stops determine min-content,
// natural height and painted glyph positions. No available-width input.
[[nodiscard]] Size preformatted_text(const LabelElement& label, DpiScale scale, PaintList* paint = nullptr);

} // namespace cgpui::flex_detail
