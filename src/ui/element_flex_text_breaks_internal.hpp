#pragma once

#include "cgpui/renderer/text/text_measurement.hpp"

namespace cgpui::flex_detail {

// Called in grapheme order on a single shaped run.
class ScriptBreaks {
 public:
  explicit ScriptBreaks(const TextMeasurement& measurement) : run_(measurement.shape_run) {}
  [[nodiscard]] bool before(const TextGraphemeColumn& column);

 private:
  const TextShapeRun& run_;
  std::size_t index_ = 0;
  bool ideographic_ = false;
  bool alphabetic_ = false;
};

} // namespace cgpui::flex_detail
