#pragma once

#include "cgpui/ui/element_text_nodes.hpp"
#include "cgpui/ui/grid_content.hpp"
#include "cgpui/ui/grid_intrinsic.hpp"

namespace cgpui::flex_detail {

// Retain the original text so adjacent runs can be collapsed again after
// removal. A caller-supplied label remains a separate widget.
struct AnonymousText final : LabelElement, GridIntrinsicMeasurement {
  AnonymousText(std::string raw, GridWhiteSpace mode, bool css);
  [[nodiscard]] float grid_min_content_width(DpiScale scale) const override;
  [[nodiscard]] LayoutOutput layout(LayoutInput input) const override;
  void paint(PaintList& list) const override;

  std::string source;
  GridWhiteSpace whitespace;
  bool css;
};

} // namespace cgpui::flex_detail
