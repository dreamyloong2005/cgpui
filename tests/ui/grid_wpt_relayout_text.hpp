#pragma once

#include "grid_wpt_style.hpp"
#include "grid_wpt_lane_text.hpp"
#include "cgpui/ui/element_grid.hpp"
#include "cgpui/ui/element_text_nodes.hpp"

#include <cmath>
#include <iomanip>
#include <limits>

namespace grid_wpt {

// DOMRect comparisons without a fixture font use CGPUI's own text
// measurement, line breaking, clipping and actual Grid allocations.
// The protocol carries the collapsed text, not any measured advances.
class TextTree {
 public:
  explicit TextTree(const Request& r) : r_(r), labels_(r.underlying) {}

  cgpui::AnyElement item(int depth) {
    using namespace cgpui;
    if (depth > 3 || index_ >= r_.boxes.size())
      throw std::runtime_error("unsupported text grid depth or missing box");
    const auto& b = r_.boxes[index_++];
    AnyElement result;
    auto style = style_for(b);
    if (b.values.contains("child_count")) {
      const auto count = b.get("child_count");
      if (!(count >= 1 && count <= 3 && std::floor(count) == count))
        throw std::runtime_error("invalid text grid children");
      auto context = r_.context;
      if (context.profile == GridCssProfile::lanes) context.profile = GridCssProfile::non_lanes;
      auto grid = std::make_unique<GridElement>(
          checked(parse_grid_template(b.tracks, context)), StyleState{.base = style});
      for (int i = 0; i < count; ++i) grid->children().push_back(item(depth + 1));
      result = std::move(grid);
    } else {
      std::string text;
      if (!std::getline(labels_, text, '\x1e') || text.empty())
        throw std::runtime_error("missing native text");
      if (b.get("heading")) {
        // HTML h2 defaults: bold, 1.5em, .83em block margins.
        FontDescriptor heading;
        heading.weight = font_weight_bold;
        style = style.with_font(heading).with_font_size(1.5F * r_.context.em);
        style.margin.top = style.margin.bottom = .83F * style.font_size;
      }
      result = std::make_unique<LabelElement>(std::move(text), style);
      if (b.get("measure_leaf")) measured_.push_back(result.get());
    }
    configure(*result, b, checked(parse_grid_placement(b.css, r_.context)));
    return result;
  }

  void populate(cgpui::GridElement& root) {
    while (index_ < r_.boxes.size()) root.children().push_back(item(1));
    std::string extra;
    if (root.children().empty() || std::getline(labels_, extra, '\x1e'))
      throw std::runtime_error("text grid and labels disagree");
  }

  const auto& leaves() const { return measured_; }

 private:
  const Request& r_;
  std::istringstream labels_;
  std::size_t index_ = 1;
  std::vector<const cgpui::Element*> measured_;
};

inline float text_height(const cgpui::Element& item) {
  const auto bounds = item.layout_bounds();
  if (!bounds || !std::isfinite(bounds->size.height) || bounds->size.height <= 0)
    throw std::runtime_error("missing positive native height");
  return bounds->size.height;
}

inline std::string relayout_text(const Request& r) {
  using namespace cgpui;
  const auto& b = r.boxes.front();
  GridElement root(checked(parse_grid_template(r.css, r.context)), {.base = style_for(b)});
  TextTree tree(r);
  tree.populate(root);
  std::ostringstream out;
  out << std::setprecision(std::numeric_limits<float>::max_digits10);
  if (b.values.contains("new_width")) {
    if (root.children().size() != 1 || !tree.leaves().empty())
      throw std::runtime_error("expected one item in the resizing grid");
    for (const auto width : {b.get("frame_width"), b.get("new_width")}) {
      if (!(width > 0)) throw std::runtime_error("invalid parent width");
      LayoutInput input;
      input.constraints.max_size.width = width;
      (void)root.layout(input);
      out << text_height(root) << ' ';
    }
  } else {
    if (tree.leaves().size() != 3 || root.children().size() != tree.leaves().size())
      throw std::runtime_error("expected three nested subgrid leaves");
    if (r.context.profile == GridCssProfile::lanes)
      layout_lane_text(root, b);
    else
      (void)root.layout({});
    for (const auto* leaf : tree.leaves()) out << text_height(*leaf) << ' ';
  }
  return out.str();
}

} // namespace grid_wpt
