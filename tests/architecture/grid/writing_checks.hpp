#pragma once

#include "subgrid_feedback_checks.hpp"
namespace framework_checks {
inline void check_grid_writing() {
  check_grid_subgrid_feedback();
  check_limits({
    {"src/ui/element_grid_probe_cache_internal.hpp", 38},
    {"src/ui/element_grid_probe_cache.cpp", 75},
    {"src/ui/element_grid_cross_basis_internal.hpp", 32},
    {"src/ui/element_grid_cross_basis.cpp", 70},
    {"tests/ui/grid_nested_feedback_test.cpp", 135},
  });
  require(has(read("src/ui/element_grid_probe_cache.cpp"), "ProbeCache::measure(") &&
              has(read("src/ui/element_grid_layout.cpp"), "probes_.measure(") &&
              has(read("src/ui/element_grid_subgrid_axis.cpp"), "source.indefinite") &&
              has(read("src/ui/element_grid_cross_basis.cpp"), "CrossBasis::area(") &&
              has(read("src/ui/element_grid_layout.cpp"), "cross.area(") &&
              has(read("src/ui/element_grid_orthogonal.cpp"), "CrossBasis::final_estimate(") &&
              has(read("src/ui/element_grid_dimensions.cpp"), "size_tracks(true)") &&
              has(read("src/ui/element_grid_container_limits.cpp"), "probe.size_tracks(width)") &&
              has(read("tests/ui/mcpp.toml"), "grid_nested_feedback_test.cpp"),
          "nested Grid and intrinsic limit probes must share area-dependent track sizing");
  const auto grid_template = read("include/cgpui/ui/grid_template.hpp");
  const auto align = read("include/cgpui/ui/grid_alignment.hpp");
  require(has(align, "enum class GridAlign") && has(align, "enum class GridDistribution") &&
              has(read("include/cgpui/ui/grid_placement.hpp"), "cgpui/ui/grid_alignment.hpp") &&
              !has(grid_template, "enum class GridDistribution"),
          "item and container alignment types share a public leaf");
  const auto writing = read("include/cgpui/ui/grid_writing_mode.hpp");
  require(has(writing, "enum class GridTextOrientation") && !has(writing, "_internal.hpp") &&
              has(read("src/ui/element_grid_writing_mode.cpp"), "GridTemplate::used_rtl()") &&
              has(read("src/ui/grid_writing_mode.cpp"), "bool grid_inline_reversed(") &&
              has(read("src/ui/element_grid_writing_mode.cpp"), "GridTemplate::axis_reversed(") &&
              has(read("src/ui/element_grid_lane_geometry.cpp"), "grid.axis_reversed(") &&
              has(read("src/ui/element_grid_alignment.cpp"), "t_.axis_reversed(") &&
              has(read("src/ui/element_grid_fragments.cpp"), "grid_inline_reversed(writing_mode, rtl)") &&
              has(read("src/ui/element_grid_snapshot.cpp"), "result.rtl = t_.used_rtl()") &&
              has(read("src/ui/grid_css_logical.cpp"), "grid_inline_reversed(") &&
              has(read("src/ui/grid_css_logical.cpp"), "grid_block_reversed("),
          "used writing direction must be shared without mutating the computed direction");
  require(has(read("src/ui/grid_css_writing_mode.cpp"), "writing_mode_keyword(") &&
              has(read("src/ui/grid_css_writing.cpp"), "writing_mode_keyword(") &&
              has(read("src/ui/grid_css_inheritance.cpp"), "writing_mode_keyword(") &&
              has(read("src/ui/grid_css_template.cpp"), "writing_mode_keyword(") &&
              has(read("src/ui/grid_css_serialize.cpp"), "writing_mode_name(") &&
              has(read("src/ui/grid_css_value_logical.cpp"), "writing_mode_name("),
          "Grid parsing, inheritance and serialization must use one writing-mode vocabulary");
  require(has(read("src/ui/grid_css_serialize_alignment.cpp"), "alignment_text(") &&
              has(read("src/ui/grid_css_serialize.cpp"), "alignment_text("),
          "overflow position serialization belongs to the Grid alignment formatter");
  require(has(read("src/ui/element_grid_absolute.cpp"), "p.unsafe_justify_self") &&
              has(read("src/ui/element_grid_lane_absolute.cpp"), "p.unsafe_align_self") &&
              has(read("src/ui/element_grid_position_alignment.cpp"), "bool unsafe"),
          "absolute positioning receives explicit overflow safety on each axis");
}

} // namespace framework_checks
