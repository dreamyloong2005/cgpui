#pragma once

#include "grid_wpt_items.hpp"
#include "grid_wpt_paint.hpp"
#include "cgpui/ui/element_scroll_nodes.hpp"

namespace grid_wpt {

// A Grid item wrapping a height:100% max-height block with an inner
// percentage scrollport. The same tree is measured intrinsically and
// then with Grid's final definite allocation.
inline std::string scroll_basis(const Request& r, const std::string& source) {
  using namespace cgpui;
  const auto& frame = r.boxes.front();
  const bool grid = !source.empty();
  std::size_t i = grid ? 2 : 1;
  if (r.kind != "reftest" || r.boxes.size() <= i+1 || r.boxes.at(i).get("height_percent") != 100)
    throw std::runtime_error("missing percentage scroll content");
  const auto& spec = r.boxes[i++];
  auto lines = std::make_unique<StyledElement>(Style{});
  const auto* content = lines.get();
  Images images;
  while (i < r.boxes.size()) {
    if (!r.boxes[i].get("paint_label")) throw std::runtime_error("expected scroll label");
    lines->children().push_back(build_item(r, i, images));
  }
  ScrollState state;
  auto port = std::make_unique<ScrollElement>(state, std::move(lines));
  const auto* viewport = port.get();
  auto inner = std::make_unique<StyledElement>(style_for(spec), std::move(port));
  const auto* scroller = inner.get();
  auto root = std::make_unique<StyledElement>(style_for(frame));
  if (grid) {
    root = std::make_unique<GridElement>(checked(parse_grid_template(source, r.context)),
                                         StyleState{.base=style_for(frame)});
    const auto& limit = r.boxes[1];
    if (!limit.get("hidden") || !limit.get("max_height") || limit.get("height_percent") != 100)
      throw std::runtime_error("expected a clipped percentage outer block");
    auto outer = std::make_unique<StyledElement>(style_for(limit), std::move(inner));
    root->children().push_back(std::make_unique<StyledElement>(Style{}, std::move(outer)));
    (void)root->layout({});
  } else {
    root->children().push_back(std::move(inner));
    const auto box = root->style().preferred_size;
    (void)root->layout({.constraints={box, box}});
  }
  const auto size = root->layout_bounds().value().size;
  const auto [origin, extent] = scroller->layout_bounds().value();
  // Empty horizontal margins, normal block width. Force both classic
  // gutters inside the resolved height; preserve the full scroll range.
  const Size client{size.width-frame.get("bar_width"), extent.height-frame.get("bar_height")};
  if (origin.x || origin.y || !(client.width > 0 && client.height > 0) || extent.height != size.height)
    throw std::runtime_error("unexpected percentage scroll frame");
  (void)viewport->layout({.constraints={client, client}});
  const auto [x, y] = state.offset();
  const auto [w, h] = state.viewport_size();
  const auto [sw, sh] = state.content_size();
  if (sw > w || sh <= h) throw std::runtime_error("unexpected label overflow");
  // Compare the full native glyph atlas stream plus the exact clip and
  // scroll range, including lines below the visible region.
  PaintList list;
  content->paint(list);
  std::ostringstream out;
  out << std::setprecision(9) << size.width << ' ' << size.height << " 0 0 " << w << ' ' << h
      << ' ' << w << ' ' << sh << " 1 1 0 " << x << ' ' << y << " : " << paint_commands(list, images);
  return out.str();
}

} // namespace grid_wpt
