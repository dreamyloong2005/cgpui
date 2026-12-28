#pragma once

namespace cgpui {

enum class GridOverflow { automatic, scroll, hidden, visible, clip };

// Physical specified values. Compute the pair after the cascade, not
// while parsing: a later declaration can undo an earlier conversion.
struct GridOverflowAxes {
  GridOverflow x = GridOverflow::visible;
  GridOverflow y = GridOverflow::visible;
  [[nodiscard]] GridOverflowAxes computed() const;
  [[nodiscard]] bool scrollable() const;
  [[nodiscard]] bool clips() const;
};

} // namespace cgpui
