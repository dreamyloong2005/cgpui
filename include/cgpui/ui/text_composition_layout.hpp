#pragma once

#include "cgpui/core/geometry.hpp"
#include "cgpui/renderer/text/text_wrapping.hpp"
#include "cgpui/ui/text_composition.hpp"

#include <cstddef>
#include <string_view>
#include <vector>

namespace cgpui {
class PaintList;
class TextModel;

// Snapshot of a model with an active composition. The optional UTF-8
// context is outside the model's visible slice; it affects direction only.
// Neither the model nor the views are retained. A nonpositive width disables
// soft wrapping. Paint at the construction scale; bounds do not reflow it.
class TextCompositionLayout {
 public:
  TextCompositionLayout(const TextModel& model, FontDescriptor font, float font_size,
                        DpiScale scale, float max_width = 0, std::string_view prefix = {},
                        std::string_view suffix = {});

  [[nodiscard]] float width() const;
  [[nodiscard]] Rect start_rect(Point origin) const;
  [[nodiscard]] Rect caret_rect(Point origin) const;
  void paint(PaintList& list, Rect bounds, Color color) const;

 private:
  TextMeasurement measurement_;
  TextWrapLayout layout_;
  std::vector<TextCompositionClause> clauses_;
  std::size_t start_, caret_begin_, caret_end_;
  bool caret_visible_;
};
} // namespace cgpui
