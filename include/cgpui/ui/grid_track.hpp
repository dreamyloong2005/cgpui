#pragma once

#include "cgpui/ui/grid_calculation.hpp"

namespace cgpui {

// A non-recursive track: the two sizing functions of minmax() are
// breadths, not track lists. A repeat expands before line resolution.
struct GridTrack {
  enum class Kind {
    fraction, pixels, automatic, percentage, min_content, max_content,
    fit_content, fit_percent, minmax
  };
  Kind kind = Kind::fraction;
  float value = 1.0F;
  Kind minimum = Kind::automatic;
  Kind maximum = Kind::automatic;
  float lower = 0;
  int repetitions = 1;
  enum class Repeat { fixed, fill, fit };
  Repeat repeat_mode = Repeat::fixed;
  // Pixel terms in calc(<percentage> + <length>), applied at used-value time.
  float offset = 0;
  float lower_offset = 0;
  // When present these replace the corresponding linear percentage terms.
  GridCalculation calculation, lower_calculation;

  [[nodiscard]] static constexpr GridTrack fr(float weight = 1) {
    return {Kind::fraction, weight};
  }
  [[nodiscard]] static constexpr GridTrack px(float size) {
    return {Kind::pixels, size};
  }
  [[nodiscard]] static constexpr GridTrack percent(float percent, float offset = 0) {
    return {.kind = Kind::percentage, .value = percent, .offset = offset};
  }
  [[nodiscard]] static constexpr GridTrack auto_size() {
    return {Kind::automatic, 0};
  }
  [[nodiscard]] static constexpr GridTrack min_content() {
    return {Kind::min_content, 0};
  }
  [[nodiscard]] static constexpr GridTrack max_content() {
    return {Kind::max_content, 0};
  }
  [[nodiscard]] static constexpr GridTrack fit_content(float limit) {
    return {Kind::fit_content, limit};
  }
  [[nodiscard]] static constexpr GridTrack fit_percent(float percent, float offset = 0) {
    return {.kind = Kind::fit_percent, .value = percent, .offset = offset};
  }
  [[nodiscard]] static constexpr GridTrack minmax(GridTrack min, GridTrack max) {
    return {.kind = Kind::minmax, .value = max.value, .minimum = min.kind,
            .maximum = max.kind, .lower = min.value, .offset = max.offset,
            .lower_offset = min.offset, .calculation = max.calculation,
            .lower_calculation = min.calculation};
  }
  [[nodiscard]] static constexpr GridTrack repeat(int count, GridTrack track) {
    track.repetitions = count;
    return track;
  }
  [[nodiscard]] static constexpr GridTrack auto_fill(GridTrack track) {
    track.repeat_mode = Repeat::fill;
    return track;
  }
  [[nodiscard]] static constexpr GridTrack auto_fit(GridTrack track) {
    track.repeat_mode = Repeat::fit;
    return track;
  }
};

} // namespace cgpui
