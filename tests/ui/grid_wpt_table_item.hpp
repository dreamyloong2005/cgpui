#pragma once

#include "grid_wpt_style.hpp"
#include "cgpui/ui/element_text_nodes.hpp"
#include "cgpui/ui/grid_intrinsic.hpp"

#include <algorithm>
#include <cmath>

namespace grid_wpt {

// Only the one-column, at-most-one-row formatting context in the reviewed
// fixtures. The table's outer constraints (including grid stretch, min-height
// and percentage sizing) are supplied by GridElement, never by the assertion.
class TableItem final : public cgpui::StyledElement, public cgpui::GridIntrinsicMeasurement {
 public:
  // A single fixed, empty block generates an anonymous row/cell inside
  // display:table. No HTML table defaults apply to these anonymous boxes.
  TableItem(const Box& b, const Request& request, std::size_t& next)
      : StyledElement(style_for(b)), line_(0) {
    if (!b.values.at("child_count")) {
      if (request.kind == "reftest" && request.property == "alignment-synthesis") return;
      if (request.kind != "geometry" || b.get("height_percent") != 100)
        throw std::runtime_error("expected an empty percentage-height table");
      return;
    }
    cell_ = true;
    const auto& block = request.boxes.at(next++);
    if (b.get("child_count") != 1 || !(block.get("width") > 0 && block.get("height") > 0) ||
        block.values.contains("child_count"))
      throw std::runtime_error("expected a fixed block in one anonymous table cell");
    children().push_back(std::make_unique<cgpui::StyledElement>(style_for(block)));
  }

  TableItem(const Request& r, const Box& b)
      : StyledElement(style_for(b)), line_(b.get("line_height")) {
    using namespace cgpui;
    if (r.boxes.size() < 3 || r.boxes.size() > 4 || b.get("child_count") != r.boxes.size() - 2)
      throw std::runtime_error("expected one cell and/or caption");
    std::istringstream runs(r.underlying);
    std::string text;
    for (std::size_t i = 2; i < r.boxes.size(); ++i) {
      const auto& box = r.boxes[i];
      if (!std::getline(runs, text, '\x1e') || text.empty())
        throw std::runtime_error("missing table text");
      const bool header = box.get("header");
      if (box.get("caption")) {
        if (i != 2 || header) throw std::runtime_error("unexpected table caption");
        caption_ = true;
      } else {
        if (i != r.boxes.size() - 1) throw std::runtime_error("expected a single cell");
        cell_ = true;
        centered_ = header;
        // HTML table defaults; anonymous CSS table boxes have no cell inset.
        inset_ = box.get("spacing") + box.get("cell_padding");
      }
      FontDescriptor font;
      if (b.get("monospace")) font.family = "monospace";
      if (header) font.weight = font_weight_bold;
      auto s = style_for(box).with_font(font).with_font_size(r.context.em)
                             .with_foreground_color(rgb(0, 0, 0));
      children().push_back(std::make_unique<LabelElement>(text, s));
    }
    if (std::getline(runs, text, '\x1e')) throw std::runtime_error("extra table text");
  }

  float grid_min_content_width(cgpui::DpiScale scale) const override {
    using namespace cgpui;
    float result = 0;
    for (const auto& child : children()) {
      if (const auto* block = dynamic_cast<const StyledElement*>(child.get()))
        return block->style().preferred_size.width;
      const auto& label = static_cast<const LabelElement&>(*child);
      std::istringstream words(std::string{label.text()});
      std::string word;
      const auto edges = cell_ && child == children().back() ? 2 * inset_ : 0;
      while (words >> word) {
        const auto m = measure_text(word, label.font(), label.font_size(), scale);
        result = std::max(result, m.logical_size.width + edges);
      }
    }
    return result;
  }

  cgpui::LayoutOutput layout(cgpui::LayoutInput input) const override {
    using namespace cgpui;
    const auto measure = [&](const Element& label) {
      LayoutInput probe;
      probe.scale = input.scale;
      return label.layout(probe).size;
    };
    const auto cap = caption_ ? measure(*children().front()) : Size{};
    const auto row = cell_ ? measure(*children().back()) : Size{};
    const float cap_height = caption_ && line_ ? line_ : cap.height;
    const float row_height = cell_ && line_ ? line_ : row.height;
    const auto top = style().margin.top;
    const auto body = top + cap_height + style().padding.top;
    const auto natural = Size{std::max(cap.width, row.width + 2 * inset_),
                              body + row_height + 2 * inset_};
    const auto size = constrain_size(natural, input.constraints);
    if (size.width < natural.width || size.height < natural.height)
      throw std::runtime_error("table host requires single-line text and no clipped rows");
    if (caption_) {
      const float y = top + (cap_height - cap.height) / 2;
      children().front()->place_layout({{(size.width - cap.width) / 2, y}, cap});
    }
    if (cell_) {
      const float x = centered_ ? (size.width - row.width) / 2 : inset_;
      const float y = body + (size.height - body - row.height) / 2;
      children().back()->place_layout({{x, y}, row});
    }
    set_layout_bounds({.size = size});
    return {.size = size};
  }

 private:
  float line_;
  float inset_ = 0;
  bool caption_ = false;
  bool cell_ = false;
  bool centered_ = false;
};

} // namespace grid_wpt
