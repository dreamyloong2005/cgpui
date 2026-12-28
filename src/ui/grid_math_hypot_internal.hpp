#pragma once

#include <cmath>
#include <functional>

namespace cgpui::grid_detail {

// CSS Values §10.5. Keep the accumulator in double and avoid squaring
// finite lengths directly. The postfix evaluator uses hundredths of px.
template <class Range, class Project = std::identity>
[[nodiscard]] double vector_length(const Range& values, Project project = {}, double first = 0) {
  double result = std::abs(first);
  for (const auto& v : values) result = std::hypot(result, static_cast<double>(project(v)));
  return result;
}

} // namespace cgpui::grid_detail
