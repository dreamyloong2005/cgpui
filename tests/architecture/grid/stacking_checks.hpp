#pragma once

#include "../framework_fixes_checks.hpp"

namespace framework_checks {

inline void check_grid_stacking() {
  check_limits({
    {"tests/architecture/grid/stacking_checks.hpp", 53},
    {"src/ui/element_grid_layer_index_internal.hpp", 38},
    {"src/ui/element_grid_layer_clip.cpp", 40},
    {"src/ui/element_grid_layer_collection.cpp", 95},
    {"src/ui/element_grid_block_position_internal.hpp", 20},
    {"src/ui/element_grid_static_block_internal.hpp", 30},
    {"src/ui/element_grid_static_block.cpp", 60},
    {"tests/ui/grid_stacking_context_test.cpp", 115},
    {"tests/ui/grid_stacking_clip_test.cpp", 90},
    {"tests/ui/grid_stacking_overflow_test.cpp", 90},
    {"tests/ui/grid_overflow_padding_test.cpp", 80},
    {"tests/ui/grid_static_grid_direction_test.cpp", 90},
    {"tests/ui/grid_css_z_index_test.cpp", 90},
    {"tests/ui/grid_static_block_position_test.cpp", 105},
    {"tests/ui/grid_static_block_align_test.cpp", 105},
    {"tests/ui/grid_static_block_direction_test.cpp", 110},
  });
  const auto tests = read("tests/ui/mcpp.toml");
  const auto collection = read("src/ui/element_grid_layer_collection.cpp");
  const auto position = read("src/ui/element_grid_relative_item.cpp");
  require(has(collection, "HostLayers::collect(") && has(collection, "establishes_block_cb(") &&
              has(position, "padding_bounds(") && has(position, "establishes_block_cb(") && has(position, ".block_width") &&
              has(read("src/ui/element_grid_static_block.cpp"), "StaticAnchor::block_origin(") &&
              has(read("src/ui/element_grid_layer_clip.cpp"), "LayerClips::enter(") &&
              has(read("src/ui/element_grid_layer_clip.cpp"), "LayerClips::descend(") &&
              has(tests, "grid_stacking_overflow_test.cpp") && has(tests, "grid_overflow_padding_test.cpp") &&
              has(tests, "grid_static_grid_direction_test.cpp") &&
              has(read("src/ui/element_style_nodes.cpp"), "scope.clip(child)") &&
              has(read("src/ui/element_style_paint.cpp"), "scope.clip(child)") &&
              has(tests, "grid_static_block_position_test.cpp") &&
              has(tests, "grid_static_block_align_test.cpp") &&
              has(tests, "grid_static_block_direction_test.cpp") &&
              has(tests, "grid_stacking_clip_test.cpp"),
          "Static blocks need consistent containing blocks and clipping in layout, paint and hit tests");
  require(has(read("include/cgpui/ui/grid_placement.hpp"), "std::optional<int> z_index") &&
              has(read("src/ui/grid_css_placement.cpp"), "item.placement.z_index = clamped_integer(in)") &&
              has(read("src/ui/grid_css_value_related.cpp"), "z_index_text(") &&
              has(read("src/ui/grid_css_serialize.cpp"), "z_index_text(") &&
              has(collection, "p.explicit_zero_z_index") &&
              has(tests, "grid_stacking_context_test.cpp") && has(tests, "grid_css_z_index_test.cpp"),
          "Grid parsing, serialization and traversal must distinguish auto and explicit zero");
}

} // namespace framework_checks
