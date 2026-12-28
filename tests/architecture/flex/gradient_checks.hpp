#pragma once

#include "../framework_fixes_checks.hpp"

namespace framework_checks {

inline void check_flex_gradient_ink() {
  check_limits({
    {"tests/architecture/flex/gradient_checks.hpp", 45},
    {"tests/ui/flex_wpt_paint_bands.hpp", 85},
    {"scripts/dev/flex_wpt_support/diagram_bands.py", 35},
    {"tests/ci/flex_wpt_diagram_bands_test.py", 85},
    {"tests/ui/flex_wpt_paint_stops.hpp", 65},
    {"scripts/dev/flex_wpt_support/square_gradient.py", 60},
    {"scripts/dev/flex_wpt_support/square_gradient_source.py", 70},
    {"tests/ci/flex_wpt_square_gradient_test.py", 90},
  });
  const auto dir = std::string("scripts/dev/flex_wpt_support/");
  const auto source = read(dir + "diagram_bands.py");
  const auto native = read("tests/ui/flex_wpt_paint_bands.hpp");
  const auto ink = read(dir + "diagram_ink.py");
  require(has(read(dir + "diagram_source.py"), "diagram_bands.brush(") &&
              !has(source, "expected") && !has(source, "reference") &&
              has(read("tests/ui/flex_wpt_paint.hpp"), "band_draws(in, nodes, commands)") &&
              has(native, "nodes[index]->layout_bounds()") && has(native, "cmd.solid_rect.rect") &&
              has(native, "output.emplace_back(cmd)") && !has(native, "expected"),
          "test-host gradient bands must preserve a unique native fill's order and clip");
  require(has(ink, "reference_pixels.background(") && has(ink, "draw[:len(backdrop)] != backdrop") &&
              has(ink, "reference_pixels.compare(case, frames)"),
          "verify authored stops even where children obscure them; retain the original layout check");
  const auto square = read(dir + "square_gradient.py");
  const auto query = read(dir + "square_gradient_source.py");
  require(has(native, "read_paint_bands(") && has(native, "v * extent / 100.f") &&
              has(read("tests/ui/flex_wpt_paint_stops.hpp"), "band_midpoint(") &&
              has(query, "glyph_r=") && !has(query, "expected") && !has(query, "reference") &&
              has(read(dir + "square_observed.py"), "square_gradient.compare(") &&
              has(square, "square_commands.decode(") && has(square, "trace != ordered") &&
              has(square, "reference_pixels.compare_ink(case, actual)"),
          "recheck native clip and hidden band geometry separately from final square composition");
}

} // namespace framework_checks
