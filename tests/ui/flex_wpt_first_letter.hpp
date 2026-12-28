#pragma once

#include "grid_wpt_protocol.hpp"
#include "cgpui/ui/grid_text.hpp"

namespace flex_wpt {

// Flex and Grid containers both interrupt propagation of a first-letter
// pseudo-element. A following in-flow block also starts a new scope.
inline void apply_first_letter(grid_wpt::Box& run) {
  const auto scope = run.get("text_first_scope");
  if (!scope) return;
  if (scope != 1 && scope != 2) throw std::runtime_error("invalid first-letter scope");
  using namespace cgpui;
  GridTextScope outer;
  GridTextScope container{.grid_container=true};
  GridTextScope own{.preceding_content=scope == 2};
  if (run.values.contains("text_letter_outer")) outer.first_letter = run.get("text_letter_outer");
  if (run.values.contains("text_letter_flex")) container.first_letter = run.get("text_letter_flex");
  if (run.values.contains("text_letter_own")) own.first_letter = run.get("text_letter_own");
  const GridTextScope flex_path[]{outer, container, own};
  const GridTextScope after_path[]{outer, own};
  const auto path = scope == 1 ? std::span<const GridTextScope>(flex_path)
                               : std::span<const GridTextScope>(after_path);
  run.values["line_height"] = grid_text_first_height(run.get("line_height"), path).value();
}

} // namespace flex_wpt
