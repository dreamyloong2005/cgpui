#pragma once

#include "grid_wpt_style.hpp"
#include "grid_wpt_paint.hpp"
#include "cgpui/ui/element_grid.hpp"
#include "cgpui/ui/element_layout_nodes.hpp"

namespace grid_wpt {

// Two animation frames precede insertion. Only the new leaf may be
// constructed after laying out the Grid and its live formatting context.
inline std::string insert_absolute(const Request& r, cgpui::GridElement& root) {
  using namespace cgpui;
  if (r.kind != "reftest" || r.boxes.size() < 3 || r.boxes.size() > 4 ||
      !r.boxes.back().get("absolute") || !root.children().empty())
    throw std::runtime_error("invalid positioned child insertion");
  const auto& host = r.boxes[1];
  AnyElement container;
  if (host.get("insert_flex")) {
    auto flex = std::make_unique<FlexElement>(FlexDirection::row);
    flex->set_box_style(style_for(host));
    flex->set_align_items(AlignItems::stretch);
    container = std::move(flex);
  } else if (!host.tracks.empty()) {
    container = std::make_unique<GridElement>(checked(parse_grid_template(host.tracks, r.context)),
                                               StyleState{.base=style_for(host)});
  } else {
    container = std::make_unique<StyledElement>(style_for(host));
  }
  auto& item = *root.children().emplace_back(std::move(container));
  configure(item, host, checked(parse_grid_placement(host.css, r.context)));
  const auto append = [&](const Box& box) -> const Element& {
    auto child = std::make_unique<StyledElement>(style_for(box));
    const auto* leaf = child.get();
    configure(*child, box, checked(parse_grid_placement(box.css, r.context)));
    if (auto* flex = dynamic_cast<FlexElement*>(&item)) flex->append_child(std::move(child));
    else dynamic_cast<StyledElement&>(item).children().push_back(std::move(child));
    return *leaf;
  };
  if (r.boxes.size() == 4) (void)append(r.boxes[2]);
  (void)root.layout_grid({});
  const auto before = item.layout_bounds().value().size;
  const auto& child = append(r.boxes.back());
  (void)root.layout_grid({});
  const auto after = item.layout_bounds().value().size;
  if (before.width != after.width || before.height != after.height || !child.layout_bounds())
    throw std::runtime_error("insertion changed the item size or skipped the positioned child");
  return paint(root);
}

// A single unpainted block child of an auto-sized item changes height.
// The parent and the absolute overlay must be remeasured, not rebuilt.
struct EmptyBlock final : cgpui::StyledElement {
  EmptyBlock() : StyledElement(cgpui::Style{}) {}
  float height = 0;
  cgpui::LayoutOutput layout(cgpui::LayoutInput input) const override {
    input.constraints.min_size.height = input.constraints.max_size.height = height;
    return StyledElement::layout(input);
  }
};

inline void update_position(const Request& r, cgpui::GridElement& root, cgpui::LayoutInput input) {
  using namespace cgpui;
  const auto& b = r.boxes.front();
  const auto i = b.get("change_index", -1);
  if (r.kind != "reftest" || !(i >= 0 && i < root.children().size()) || i != std::floor(i))
    throw std::runtime_error("invalid position mutation index");
  auto* target = root.children().at(static_cast<std::size_t>(i)).get();
  if (b.get("change_descendant")) {
    auto& children = dynamic_cast<StyledElement&>(*target).children();
    if (children.size() != 1) throw std::runtime_error("ambiguous positioned descendant");
    target = children.front().get();
  }
  if (b.values.contains("changed_child_height")) {
    auto& children = dynamic_cast<StyledElement&>(*target).children();
    if (!children.empty()) throw std::runtime_error("expected one empty block");
    auto child = std::make_unique<EmptyBlock>();
    auto& leaf = *child;
    children.push_back(std::move(child));
    (void)root.layout_grid(input);
    if (leaf.layout_bounds().value().size.height != 0) throw std::runtime_error("nonempty block");
    leaf.height = b.get("changed_child_height");
    return;
  }
  (void)root.layout_grid(input);
  if (!target->layout_bounds()) throw std::runtime_error("initial positioned layout missing");
  if (r.to == "position:absolute") {
    auto p = target->grid_placement();
    p.external_containing_block = Rect{{-8, -8}, {800, 600}};
    target->set_position(Position::absolute);
    target->set_grid_placement(p);
  } else {
    const auto& original = r.boxes.at(static_cast<std::size_t>(i) + 1 + bool(b.get("change_descendant")));
    configure(*target, original, checked(parse_grid_placement(original.css + ";" + r.to, r.context)));
  }
}

} // namespace grid_wpt
