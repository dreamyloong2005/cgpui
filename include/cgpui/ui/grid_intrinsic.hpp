#pragma once

#include "cgpui/core/pixel_scale.hpp"
#include <optional>

namespace cgpui {

enum class GridBaselineKind { alphabetic, central };

// Optional for custom widgets which can wrap. Return the outer min-content
// width in logical pixels, including any padding and margins. The ordinary
// unconstrained layout still supplies the max-content width.
class GridIntrinsicMeasurement {
 public:
  virtual ~GridIntrinsicMeasurement() = default;
  [[nodiscard]] virtual float grid_min_content_width(DpiScale scale) const = 0;
  // Vertical runs wrap at the available height. Returning a minimum here
  // requests a second width measurement with the fitted grid area height.
  [[nodiscard]] virtual std::optional<float> grid_min_content_height(DpiScale scale) const;
  // Distance from the outer left (width=true) or top edge. Returning no
  // value requests baseline synthesis by the grid alignment algorithm.
  [[nodiscard]] virtual std::optional<float> grid_baseline(
      Size size, DpiScale scale, bool last, bool width) const;
  // CSS Align §9.3: select the alignment context's dominant baseline
  // from a line's baseline set. Single-baseline widgets need not override.
  [[nodiscard]] virtual std::optional<float> grid_alignment_baseline(
      Size size, DpiScale scale, bool last, bool width, GridBaselineKind kind) const;
};

} // namespace cgpui
