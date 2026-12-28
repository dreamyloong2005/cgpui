#pragma once

#include "grid_wpt_items.hpp"
#include "grid_wpt_paragraph.hpp"
#include "grid_wpt_paint.hpp"

namespace grid_wpt {

// Paint both the paragraph and its following block. A different caption
// can change line breaks as well as ink, even for identical grid diagrams.
inline std::string captioned_block(const Request& r) {
  using namespace cgpui;
  const auto count = r.boxes.front().get("caption_runs");
  if (!(count > 0 && count <= 128 && count == std::floor(count) && count+1 < r.boxes.size()))
    throw std::runtime_error("invalid caption runs");
  std::size_t i = static_cast<std::size_t>(count) + 1;
  auto header = r;
  header.boxes.resize(i);
  ParagraphBox paragraph(header, grid_text_first_colors(rgb(0, 0, 0), {}),
                         {.family=header.boxes.front().default_family});
  LayoutInput input;
  input.constraints.min_size.width = input.constraints.max_size.width = 784;
  const auto height = paragraph.layout(input).size.height;
  paragraph.offset_layout({8, 0}); // body and first paragraph top margins collapse
  PaintList list;
  paragraph.paint(list);
  Images images;
  auto block = build_item(r, i, images);
  if (i != r.boxes.size()) throw std::runtime_error("unexpected sibling after diagram");
  (void)block->layout({});
  block->offset_layout({8, height});
  block->paint(list);
  return paint_commands(list, images);
}

} // namespace grid_wpt
