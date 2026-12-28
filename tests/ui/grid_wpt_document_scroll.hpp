#pragma once

#include "grid_wpt_scrollport.hpp"

namespace grid_wpt {

// A viewport-tall body overflows vertically by its UA margins. HTML
// propagates body overflow to the viewport. The initial hidden flush and
// final auto layout must use the same Grid and the same children.
inline std::string document_scroll(const Request& r, const std::string& source) {
  using namespace cgpui;
  if (r.kind != "reftest" || r.boxes.size() != 3 || !r.boxes[1].get("paint_label") ||
      !r.boxes[2].get("paint_label")) throw std::runtime_error("expected two body labels");
  const auto& b = r.boxes.front();
  const Size frame{b.values.at("document_width"), b.values.at("document_height")};
  const float margin = b.values.at("body_margin"), height = b.values.at("height");
  const Size client{frame.width - b.values.at("bar_width"), frame.height};
  const Size scroll{client.width, height + margin*2};
  const float width = client.width - 2*margin;
  if (scroll.height <= client.height || !(width > 0 && margin > 0 && client.width < frame.width))
    throw std::runtime_error("expected overflow from body margins and a classic scrollbar");
  Images images;
  std::size_t i = 1;
  auto title = build_item(r, i, images);
  auto footer = build_item(r, i, images);
  PaintList list;
  if (r.property == "grid-scroll-document") {
    GridElement body(checked(parse_grid_template(source, r.context)), {.base = style_for(b)});
    body.children().push_back(std::move(title));
    body.children().push_back(std::move(footer));
    const auto flush = [&](float w) {
      LayoutInput input;
      input.constraints.min_size.width = input.constraints.max_size.width = w;
      const auto result = body.layout_grid(input);
      if (result.box.size.width != w || result.box.size.height != height ||
          result.scroll_size.width != w || result.scroll_size.height != height)
        throw std::runtime_error("unexpected overflow from body tracks");
    };
    flush(frame.width - 2*margin);
    flush(width);
    body.offset_layout({margin, margin});
    body.paint(list);
  } else if (r.property == "grid-scroll-document-block" && source.empty()) {
    // Independent reference: a centered fit-content block followed by a
    // 100% width absolute block anchored to the body's bottom edge.
    const auto size = title->layout({}).size;
    const Size strip{width, r.boxes[2].values.at("height")};
    if (size.width > width || size.height + strip.height > height)
      throw std::runtime_error("overlapping document reference");
    title->offset_layout({margin + (width-size.width)/2, margin});
    (void)footer->layout({.constraints = {strip, strip}});
    footer->offset_layout({margin, margin + height - strip.height});
    title->paint(list);
    footer->paint(list);
  } else {
    throw std::runtime_error("unknown document scroll program");
  }
  // The native glyph comparator composites only the 800x600 viewport;
  // the last body margin and bottom of the strip may extend below it.
  return scroll_result(frame, {{}, client}, scroll, false, true, 0, {}, list, images);
}

} // namespace grid_wpt
