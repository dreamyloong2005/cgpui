#pragma once
#include "grid_wpt_frame.hpp"
#include "grid_wpt_style.hpp"

namespace grid_wpt {

// Emit the inline advance, actual exposed baseline and glyph stream. The
// surrounding words are unchanged; matching only the inner pixels would
// miss a baseline shift of the whole atomic inline.
inline std::string alignment_line(const Request& request, const std::string& source) {
  using namespace cgpui;
  if (request.kind != "reftest" || request.boxes.size() != 2)
    throw std::runtime_error("expected one inline text run");
  const auto& host = request.boxes.front();
  auto text = request.boxes.back();
  const bool vertical = text.get("vertical") != 0;
  if (!text.get("paint_label") || !text.values.contains("text_char_0") ||
      (vertical && (!text.get("sideways") || text.get("vertical_rl"))))
    throw std::runtime_error("unexpected writing mode in baseline probe");
  measure_paint_label(text);
  const PaintLabel label(text);
  const auto line = label.measure(label.text);
  if (text.values.contains("word_1") || !text.values.contains("word_0"))
    throw std::runtime_error("expected an unbreakable inline label");
  const float h = line.logical_size.height;
  const float baseline = line.line_metrics.baseline;
  // A clockwise rotation puts the ascent on the physical right.
  text.values[vertical ? "baseline_x" : "baseline_y"] = vertical ? h - baseline : baseline;
  if (!host.get("inline_block") && !host.get("flex_line")) {
    GridElement root(checked(parse_grid_template(source, request.context)), {.base=style_for(host)});
    root.children().push_back(std::make_unique<AhemBox>(text, style_for(text)));
    (void)root.layout_grid({});
    if (!root.block_baseline()) throw std::runtime_error("missing exported line baseline");
    auto panel = request;
    panel.property = "grid-panel";
    return framed_paint(panel, root, {});
  }

  // Independent controls: one fixed inline-block, or a shrink-wrapped
  // single anonymous flex item with its natural advance and no siblings.
  const auto style = style_for(vertical ? text : host);
  auto size = style.preferred_size;
  if (!vertical) {
    size.width = line.logical_size.width;
    size.height += style.padding.top;
  }
  if (host.get("inline_block") != vertical || host.get("flex_line") != !vertical ||
      !(size.width > 0 && size.height > 0))
    throw std::runtime_error("invalid inline control size");
  AhemBox control(text, style);
  LayoutInput input;
  input.constraints.min_size = input.constraints.max_size = size;
  (void)control.layout(input);
  PaintList list;
  control.paint(list);
  std::ostringstream out;
  out << std::setprecision(std::numeric_limits<float>::max_digits10)
      << size.width << ' ' << size.height << ' '
      << (vertical ? h - baseline : style.padding.top + baseline) << " : "
      << paint_commands(list, {});
  return out.str();
}

} // namespace grid_wpt
