#pragma once

#include <string_view>
#include <vector>

namespace cgpui::grid_css {

enum Field {
  rows, columns, areas, auto_rows, auto_columns, flow,
  row_start, column_start, row_end, column_end, row_gap, column_gap,
  align_items, justify_items, align_content, justify_content, align_self, justify_self,
  display, inline_size, block_size, min_inline_size, min_block_size, max_inline_size, max_block_size,
  writing_mode, text_orientation, text_direction, item_order, z_index,
  aspect_ratio, break_before, break_after, break_inside, widows, orphans,
  margin_top, margin_right, margin_bottom, margin_left,
  margin_inline_start, margin_inline_end, margin_block_start, margin_block_end,
  inset_top, inset_right, inset_bottom, inset_left,
  inset_inline_start, inset_inline_end, inset_block_start, inset_block_end,
  padding_top, padding_right, padding_bottom, padding_left,
  padding_inline_start, padding_inline_end, padding_block_start, padding_block_end,
  min_width, min_height, max_width, max_height, item_width, item_height,
  overflow_x, overflow_y, overflow_inline, overflow_block,
  contain, container_type,
  lane_direction, lane_pack, fit_tolerance, field_count
};

using Fields = std::vector<Field>;
[[nodiscard]] Fields longhands(std::string_view name);
[[nodiscard]] std::string_view field_name(Field field);
} // namespace cgpui::grid_css
