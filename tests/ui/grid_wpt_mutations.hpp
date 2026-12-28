#pragma once

#include "grid_wpt_ahem.hpp"
#include "cgpui/ui/element_grid.hpp"
#include "cgpui/ui/element_text_nodes.hpp"

#include <cmath>

namespace grid_wpt {

// A containing block with a definite width. Fixed grid heights supply
// exact allocations; a percentage height stays on the GridElement and
// resolves against the frame's block constraint in both layout passes.
class MutationFrame final : public cgpui::StyledElement {
 public:
  MutationFrame(const Box& box, const Box& item, const Box* update,
                const cgpui::GridCssContext& context, std::string operation)
      : StyledElement(cgpui::Style{}), box_(box), item_(item), update_(update),
        operation_(std::move(operation)) {
    cgpui::StyleState state;
    if (box.values.contains("height_percent"))
      state.base.percentage_size.height = box.get("height_percent");
    auto grid = std::make_unique<cgpui::GridElement>(
        checked(cgpui::parse_grid_template(box.tracks, context)), state);
    grid->children().push_back(text(item));
    children().push_back(std::move(grid));
    resize({box.get("frame_width"), box.get("frame_height")});
  }

  cgpui::LayoutOutput layout(cgpui::LayoutInput input) const override {
    input.constraints = {};
    input.constraints.max_size = resolved_style({}, {}).preferred_size;
    if (!box_.values.contains("height_percent"))
      input.constraints.min_size.height = input.constraints.max_size.height;
    const auto result = child()->layout(input);
    set_layout_bounds({.size = result.size});
    return result;
  }

  void mutate(const cgpui::GridCssContext& context) {
    auto& grid = static_cast<cgpui::GridElement&>(*child());
    if (!grid.layout_bounds() || !grid.child()->layout_bounds())
      throw std::runtime_error("initial layout was not flushed");
    if (operation_ == "template") {
      grid.set_grid_template(checked(cgpui::parse_grid_template(box_.css, context)));
    } else if (operation_ == "constraints") {
      resize({box_.get("new_width", box_.get("frame_width")),
              box_.get("new_height", box_.get("frame_height"))});
    } else if (update_ && operation_ == "text") {
      static_cast<AhemBox&>(*grid.child()).replace_text(*update_);
    } else if (update_ && operation_ == "inner-html") {
      // element.innerHTML += markup reparses both the old and new children.
      grid.children().clear();
      grid.children().push_back(text(item_));
      grid.children().push_back(text(*update_));
    } else {
      throw std::runtime_error("unexpected mutation");
    }
  }

  long measured_height() const {
    const auto& grid = static_cast<const cgpui::GridElement&>(*child());
    // The new item is the only .test in the innerHTML insertion case.
    const auto& item = grid.children().back();
    const auto bounds = item->layout_bounds();
    if (!bounds || !std::isfinite(bounds->size.height))
      throw std::runtime_error("missing mutated item geometry");
    return std::lround(bounds->size.height);
  }

 private:
  const Box& box_;
  const Box& item_;
  const Box* update_;
  std::string operation_;

  static std::unique_ptr<AhemBox> text(const Box& run) {
    if (run.get("space_width") <= 0 || run.get("word_0") <= 0)
      throw std::runtime_error("mutation requires one Ahem run");
    return std::make_unique<AhemBox>(run, cgpui::Style{});
  }

  void resize(cgpui::Size size) {
    if (!(size.width > 0 && size.height > 0))
      throw std::runtime_error("mutation requires a definite frame");
    set_inline_style(cgpui::StyleOverlay{}.with_preferred_size(size));
  }
};

inline std::string relayout_mutations(const Request& r) {
  using namespace cgpui;
  if (r.boxes.front().get("anonymous_text")) {
    if (r.boxes.size() != 1 || r.underlying.empty())
      throw std::runtime_error("expected an anonymous text item");
    // The zero-width border inherits the body's current color. Whitespace
    // around the sibling text collapses into one anonymous Grid item.
    StyleState body;
    body.base.border_color = rgb(0, 0, 0);
    GridElement grid(checked(parse_grid_template(r.css, r.context)), body);
    Style child;
    child.border_color = grid.style().border_color;
    grid.children().push_back(std::make_unique<StyledElement>(child));
    grid.children().push_back(std::make_unique<LabelElement>(r.underlying));
    (void)grid.layout({});
    grid.set_grid_template(checked(parse_grid_template(r.to, r.context)));
    (void)grid.layout({});
    return "no crash";
  }
  StyledElement body(Style{});
  std::istringstream operations(r.to);
  std::string operation;
  for (std::size_t i = 1; i < r.boxes.size();) {
    const auto& frame = r.boxes.at(i++);
    if (!std::getline(operations, operation, '\x1e'))
      throw std::runtime_error("missing grid mutation");
    const bool update = operation == "text" || operation == "inner-html";
    if (frame.get("child_count") != (update ? 2 : 1) ||
        i + (update ? 2 : 1) > r.boxes.size())
      throw std::runtime_error("unexpected mutation payload");
    const auto& item = r.boxes.at(i++);
    const Box* replacement = update ? &r.boxes.at(i++) : nullptr;
    body.children().push_back(std::make_unique<MutationFrame>(
        frame, item, replacement, r.context, operation));
  }
  if (body.children().empty() || std::getline(operations, operation, '\x1e'))
    throw std::runtime_error("invalid mutation sequence");
  (void)body.layout({});
  for (auto& frame : body.children()) static_cast<MutationFrame&>(*frame).mutate(r.context);
  (void)body.layout({});
  std::ostringstream out;
  for (const auto& frame : body.children()) {
    if (frame != body.children().front()) out << ' ';
    out << static_cast<const MutationFrame&>(*frame).measured_height();
  }
  return out.str();
}

} // namespace grid_wpt
