#pragma once

#include "grid_wpt_protocol.hpp"
#include "cgpui/ui/element_grid.hpp"
#include "cgpui/ui/element_layout_nodes.hpp"
#include "cgpui/ui/element_text_nodes.hpp"

#include <algorithm>
#include <cmath>

namespace grid_wpt {

// CSS Tables §2.2.1: a floated caption is blockified *before* table
// fixup. Its placeholder needs an anonymous row and cell. Changing the
// td to inline-grid later requires a second anonymous cell in the tr.
class VerticalCellTable final : public cgpui::StyledElement {
 public:
  VerticalCellTable(const Box& frame, const std::string& text, float em)
      : StyledElement(cgpui::Style{}), gap_(frame.get("spacing")), inset_(frame.get("cell_padding")) {
    using namespace cgpui;
    auto label = std::make_unique<LabelElement>(text, Style{}.with_font_size(em));
    caption_ = label.get();
    children().push_back(wrap(wrap(std::move(label))));
    auto row = wrap(std::make_unique<StyledElement>(Style{}.with_padding(EdgeSizes::all(inset_))));
    row_ = row.get();
    children().push_back(wrap(std::move(row))); // tbody
  }

  void resize(float extent) {
    if (!layout_bounds() || !row_->child()->layout_bounds() || !caption_->layout_bounds() ||
        !(extent > 0 && extent < 2*gap_ && layout_bounds()->size.height > 2*gap_))
      throw std::runtime_error("expected a measured auto-width table before collapse");
    specified_ = extent;
  }

  const cgpui::GridElement& change_display(const Request& r) {
    using namespace cgpui;
    if (!specified_ || layout_bounds()->size.height != 2*gap_ ||
        caption_->layout_bounds()->size.height <= 0 || row_->layout_bounds()->size.height != 0)
      throw std::runtime_error("missing fixed-layout flush");
    auto tracks = checked(parse_grid_template(r.css + ";" + r.to, r.context));
    if (tracks.inline_sizing != GridSizing::inline_grid || tracks.writing_mode != GridWritingMode::vertical_rl)
      throw std::runtime_error("expected an orthogonal inline grid");
    auto& cell = row_->children().front();
    const auto& style = dynamic_cast<const StyledElement&>(*cell).style_state();
    auto grid = std::make_unique<GridElement>(std::move(tracks), style);
    auto& item = *grid;
    cell = wrap(std::move(grid));
    return item;
  }

  cgpui::LayoutOutput layout(cgpui::LayoutInput input) const override {
    using namespace cgpui;
    // A single auto column. In fixed mode the first row has no specified
    // cell width, so it receives only the space left after border-spacing.
    const auto natural = caption_->layout({}).size;
    const float column = specified_ ? std::max(0.0F, specified_ - 2*gap_) : std::max(natural.width, 2*inset_);
    LayoutInput label;
    const auto word = [&](std::size_t i) {
      return measure_text(caption_->text().substr(i, 1), caption_->font(), caption_->font_size()).logical_size.width;
    };
    label.constraints.max_size.width = std::max({column, word(0), word(2)});
    const Size run = caption_->layout(label).size; // logical axes

    auto& cell = dynamic_cast<StyledElement&>(*row_->child());
    const bool anonymous = cell.child() != nullptr;
    auto& td = anonymous ? *cell.child() : cell;
    // Padding is an irreducible part of the td even at zero available
    // inline content size. The block axis stays unconstrained.
    input.constraints.max_size.height = std::max(column, 2*inset_);
    if (!anonymous) input.constraints.min_size.height = input.constraints.max_size.height;
    const Size size = td.layout(input).size;
    const float row = anonymous ? std::max(size.width, natural.height) : size.width;
    const Rect body{{gap_, gap_}, {row, column}};
    const Rect first{{2*gap_ + row, gap_}, {run.height, column}};
    const Size table{first.origin.x + first.size.width + gap_, column + 2*gap_};
    // Place the two rows from right to left; the end float can overhang
    // its containing cell. The inline-grid is centered in the line strut.
    set_layout_bounds({.size=table});
    children().front()->set_layout_bounds(first);
    dynamic_cast<StyledElement&>(*children().front()).child()->set_layout_bounds(first);
    caption_->place_layout({{first.origin.x, gap_ + column - run.width}, {run.height, run.width}});
    children().back()->set_layout_bounds(body);
    row_->set_layout_bounds(body);
    if (anonymous) cell.set_layout_bounds(body);
    td.place_layout({{gap_ + (row-size.width)/2, gap_}, size});
    return {.size=table};
  }

 private:
  static std::unique_ptr<cgpui::StyledElement> wrap(cgpui::AnyElement child) {
    return std::make_unique<cgpui::StyledElement>(cgpui::Style{}, std::move(child));
  }
  cgpui::LabelElement* caption_;
  cgpui::StyledElement* row_;
  float gap_, inset_, specified_ = 0;
};

inline std::string table_cell_crash(const Request& r) {
  using namespace cgpui;
  const auto& frame = r.boxes.front();
  if (r.kind != "crash" || r.boxes.size() != 2 || !frame.get("fixed_table") || !frame.get("float_end") ||
      r.underlying.size() != 3 || r.underlying[1] != ' ' || !(frame.get("cell_padding") > 0) ||
      !(r.boxes[1].get("height") > r.context.viewport_height && r.context.viewport_height > 0))
    throw std::runtime_error("incomplete vertical table document");
  VerticalStackElement body;
  const float margin = frame.get("margin");
  body.set_box_style(Style{}.with_margin(EdgeSizes::all(margin)));
  auto table = std::make_unique<VerticalCellTable>(frame, r.underlying, r.context.em);
  auto& retained = *table;
  body.append_child(std::move(table));
  body.append_child(std::make_unique<FixedSizeElement>(
      Size{r.context.viewport_width - 2*margin, r.boxes[1].get("height")}));
  const auto flush = [&] {
    const auto height = body.layout({}).size.height;
    const float top = body.children().back()->layout_bounds().value().origin.y;
    if (!std::isfinite(height) || !(height > r.context.viewport_height) || top <= margin)
      throw std::runtime_error("missing table or overflowing sibling");
  };
  flush();
  retained.resize(frame.get("next_inline"));
  flush();
  const auto& grid = retained.change_display(r);
  flush();
  if (!grid.layout_bounds() || grid.block_baseline() || !(grid.layout_bounds()->size.height > 0))
    throw std::runtime_error("empty inline-grid was not laid out");
  return {};
}

} // namespace grid_wpt
