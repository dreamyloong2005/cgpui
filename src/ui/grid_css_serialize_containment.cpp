#include "grid_css_serialize_internal.hpp"

namespace cgpui::grid_css {

std::string container_type_value(GridSizeContainment type) {
  if (type == GridSizeContainment::size) return "size";
  if (type == GridSizeContainment::inline_size) return "inline-size";
  return "normal";
}

// CSS Containment §2: specified lists keep their long form in canonical
// order. A computed value or a typed template can use the equivalent
// keyword. Inline-size containment never implies full size containment.
std::string containment_value(const GridContainment& value, bool compact) {
  if (compact && value.layout && value.style && value.paint) {
    if (value.size == GridSizeContainment::size) return "strict";
    if (value.size == GridSizeContainment::none) return "content";
  }
  std::string text;
  if (value.size != GridSizeContainment::none) text = container_type_value(value.size);
  const auto append = [&](const char* word) {
    if (!text.empty()) text += ' ';
    text += word;
  };
  if (value.layout) append("layout");
  if (value.style) append("style");
  if (value.paint) append("paint");
  return text.empty() ? "none" : text;
}

} // namespace cgpui::grid_css
