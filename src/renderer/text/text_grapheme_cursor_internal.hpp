#pragma once

#include <cstddef>

namespace cgpui::detail {

// Carry the same segmentation state across borrowed text pieces as
// across successive scalars in a contiguous measurement.
class GraphemeCursor {
 public:
  [[nodiscard]] bool starts_column(char32_t codepoint);

 private:
  char32_t previous = 0;
  bool first = true;
  bool follows_joiner = false;
  std::size_t regional_count = 0;
};

} // namespace cgpui::detail
