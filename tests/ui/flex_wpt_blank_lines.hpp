#pragma once

#include "grid_wpt_protocol.hpp"
#include <cmath>

namespace flex_wpt {

// Use the native face's line height, but no advance. Each BR creates
// a line box, not an additional trailing anonymous line.
inline grid_wpt::Box blank_lines(grid_wpt::Box run) {
  const float count = run.get("text_blank_lines");
  if (!(count >= 1 && count <= 128 && count == std::floor(count)) || run.get("text_char_0") != ' ' ||
      run.values.contains("text_char_1")) throw std::runtime_error("invalid empty lines");
  run.values["word_0"] = run.values["min_content"] = run.values["max_content"] = 0;
  for (int i = 1; i < count; ++i) run.values["word_" + std::to_string(i)] = -2;
  return run;
}

} // namespace flex_wpt
