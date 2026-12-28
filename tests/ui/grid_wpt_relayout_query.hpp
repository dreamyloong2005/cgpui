#pragma once

#include "grid_wpt_style.hpp"
#include "cgpui/ui/element_grid.hpp"

#include <cmath>

namespace grid_wpt {

// A one-rule query host for an empty panel under an inline-size container.
// Its sole containing block is a borderless width:100% item. A width probe
// cannot see the panel's contents; a definite allocation re-evaluates the
// condition in the actual nested grid, not against the outer resize value.
class QueryPanel final : public cgpui::StyledElement {
 public:
  explicit QueryPanel(const Box& b)
      : StyledElement(style_for(b)), hide_below_(b.get("hide_below")) {}

  cgpui::LayoutOutput layout(cgpui::LayoutInput input) const override {
    width_ = input.constraints.max_size.width;
    if (!std::isfinite(width_) || width_ < hide_below_) {
      set_layout_bounds({});
      return {};
    }
    return StyledElement::layout(input);
  }

  float query_width() const { return width_; }

 private:
  float hide_below_;
  mutable float width_ = 0;
};

inline std::string relayout_query(const Request& r) {
  using namespace cgpui;
  const auto& boxes = r.boxes;
  if (boxes.size() < 6 || boxes.size() > 24)
    throw std::runtime_error("unexpected nested query depth");
  GridElement root(checked(parse_grid_template(r.css, r.context)));
  GridElement* inner = &root;
  const auto tail = boxes.size() - 3;
  for (std::size_t i = 1; i < tail; ++i) {
    const auto& b = boxes[i];
    auto t = checked(parse_grid_template(b.tracks, r.context));
    if (t.subgrid_columns != (i == 1) || b.get("child_count") != (i + 1 == tail ? 2 : 1))
      throw std::runtime_error("expected a column subgrid and single grid chain");
    auto child = std::make_unique<GridElement>(std::move(t));
    auto* next = child.get();
    inner->children().push_back(std::move(child));
    inner = next;
  }
  const auto& container = boxes[tail + 1];
  const auto& panel = boxes[tail + 2];
  if (container.get("width_percent") != 100 || container.get("child_count") != 1 ||
      panel.get("hide_below") <= 0 || panel.get("height") <= 0)
    throw std::runtime_error("invalid inline-size query container");
  auto leaf = std::make_unique<QueryPanel>(panel);
  const auto* queried = leaf.get();
  auto host = std::make_unique<StyledElement>(style_for(container), std::move(leaf));
  const auto* measured = host.get();
  inner->children().push_back(std::make_unique<StyledElement>(style_for(boxes[tail])));
  inner->children().push_back(std::move(host));

  std::istringstream widths(r.to);
  std::string value;
  std::ostringstream out;
  int passes = 0;
  while (std::getline(widths, value, '\x1e')) {
    std::size_t end = 0;
    const auto width = std::stof(value, &end);
    if (!(width > 0) || !std::isfinite(width) || end != value.size() || passes >= 80)
      throw std::runtime_error("invalid resize width");
    LayoutInput input;
    input.constraints.min_size.width = input.constraints.max_size.width = width;
    (void)root.layout(input);
    const auto actual = measured->layout_bounds().value().size.width;
    const auto height = queried->layout_bounds().value().size.height;
    if (!std::isfinite(actual) || !std::isfinite(height) || actual != queried->query_width())
      throw std::runtime_error("query did not see its final containing block width");
    if (passes++) out << ' ';
    out << std::lround(actual) << ' ' << std::lround(height);
  }
  if (passes < 2) throw std::runtime_error("missing query resize");
  return out.str();
}

} // namespace grid_wpt
