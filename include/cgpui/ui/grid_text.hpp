#pragma once

#include "cgpui/core/error.hpp"
#include "cgpui/core/geometry.hpp"

#include <optional>
#include <span>
#include <string>
#include <string_view>

namespace cgpui {

// CSS Grid §§5–6. From outermost to innermost; mark a preceding in-flow
// sibling on the scope that follows it. Pseudo styles belong to their box.
struct GridTextScope {
  bool grid_container = false; // Includes inline grids and grid lanes.
  bool preceding_content = false;
  std::optional<float> first_line;
  std::optional<float> first_letter;
  std::optional<Color> first_line_color;
  std::optional<Color> first_letter_color;
};

struct GridTextColors {
  Color first_line;
  Color first_letter;
};

// Resolve the first formatted line's inherited ink. The text shaper
// identifies the first-letter range; later lines keep the ordinary color.
[[nodiscard]] GridTextColors grid_text_first_colors(
    Color ordinary, std::span<const GridTextScope> path);

// First line box with one font and baseline, no floats or initial letters.
// For an anonymous item, the path ends at the generating grid container.
[[nodiscard]] Result<float> grid_text_first_height(
    float line_height, std::span<const GridTextScope> path);

// Collapse ASCII whitespace, not NBSP, across a contiguous text sequence.
// An empty result generates no anonymous grid item.
[[nodiscard]] std::string grid_anonymous_text(std::string_view text);

} // namespace cgpui
