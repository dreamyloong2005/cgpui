#pragma once

#include "grid_wpt_lane_items.hpp"
#include "grid_wpt_lane_baselines.hpp"
#include "cgpui/ui/grid_lane_geometry.hpp"
#include "cgpui/ui/grid_lane_subgrid.hpp"

namespace grid_wpt {

inline void position_lane_child(cgpui::GridElement& root, const cgpui::GridLaneLayout& result,
                                std::size_t i, const Box& n, cgpui::Size size, bool shared) {
  using namespace cgpui;
  auto& child = *root.children().at(i);
  const auto& grid = root.grid_template();
  Point shift{n.get("left") - n.get("right"), n.get("top") - n.get("bottom")};
  if (!shared) {
    (void)checked(place_grid_lane_item(grid, result, i, child, size, shift));
    return;
  }
  // Shared descendants were already measured against the inherited tracks.
  auto box = checked(grid_lane_margin_box(grid, result, i, child.grid_placement(), size));
  box.origin.x += shift.x;
  box.origin.y += shift.y;
  child.place_layout(box);
}

inline cgpui::GridLaneLayout measured_lane_flow(cgpui::GridElement& root, const Request& tree,
    std::span<const Box> leaves, cgpui::GridLaneOptions options) {
  using namespace cgpui;
  std::vector<GridLaneBox> boxes;
  for (const auto& leaf : leaves) boxes.push_back(measure_lane_item(tree, leaf));
  for (std::size_t pass = 0;; ++pass) {
    auto out = checked(layout_grid_lane_boxes(root.grid_template(), boxes, options));
    bool changed = false;
    // Resolve intrinsic widths and percentages before wrapping. Wrapping
    // can change the placement (and width) of subsequent column items.
    for (std::size_t i = 0; i < boxes.size(); ++i) {
      if (!leaves[i].values.contains("word_0")) continue;
      if (leaves[i].get("vertical")) {
        const auto& n = leaves[i];
        const float w = std::max(0.F, lane_vertical_block(n, out.sizes[i].height - lane_dy(n)) + lane_dx(n));
        changed |= w != boxes[i].max_content.width;
        boxes[i].min_content.width = boxes[i].max_content.width = w;
        continue;
      }
      const float h = lane_block(leaves[i], out.sizes[i].width);
      changed |= h != boxes[i].max_content.height;
      boxes[i].min_content.height = boxes[i].max_content.height = h;
    }
    if (!changed) {
      if (tree.boxes.front().get("lane_label_baselines"))
        out.lanes = lane_label_baselines(root.grid_template(), leaves, boxes, out.sizes, options);
      for (std::size_t i = 0; i < leaves.size(); ++i)
        position_lane_child(root, out.lanes, i, leaves[i], out.sizes[i], false);
      return std::move(out.lanes);
    }
    if (pass >= leaves.size()) throw std::runtime_error("lane box wrapping did not converge");
  }
}

inline cgpui::GridLaneLayout mixed_lane_flow(cgpui::GridElement& root,
    std::span<cgpui::GridLaneItem> items, std::span<const cgpui::GridLaneSubgrid> nested,
    std::span<const Box> leaves, cgpui::GridLaneOptions options, bool horizontal,
    cgpui::GridLayout* snapshot = nullptr) {
  using namespace cgpui;
  const std::string axis = horizontal ? "width" : "height";
  // Content height can depend on the placed lane's width. Each pass
  // fixes at least the next item in order-modified sequence: later heights
  // cannot affect its chosen track. Do not assume uniform row heights.
  GridLaneLayout result;
  for (std::size_t pass = 0;; ++pass) {
    auto measured_tree = checked(layout_grid_lane_subgrids(root.grid_template(), items, options, nested));
    result = std::move(measured_tree.lanes);
    std::size_t sub = 0;
    bool changed = false;
    for (std::size_t i = 0; i < items.size(); ++i) {
      const auto& n = leaves[i];
      const auto& a = result.areas.at(i);
      const float pad = horizontal ? lane_dx(n) : lane_dy(n);
      const float size = n.get(axis, a.grid_size * n.get(axis + "_percent", 100) / 100) + pad;
      float breadth = (n.values.contains(axis) || n.values.contains(axis + "_percent"))
                          ? size : std::max(a.grid_size, pad);
      auto& stack = items[i].stacking_size;
      const bool shared = sub < nested.size() && nested[sub].item_index == i;
      if (shared) {
        const auto child_size = measured_tree.children.at(sub++).box.size;
        breadth = horizontal ? child_size.width : child_size.height;
        const float measured = horizontal ? child_size.height : child_size.width;
        changed |= measured != stack;
        stack = measured;
      } else {
        breadth = std::max(breadth, n.get("min_" + axis));
        const auto ratio = items[i].placement.aspect_ratio;
        const float measured = n.get("missing_image") && ratio ? breadth * ratio->height / ratio->width
            : is_image_box(n)
            ? breadth * n.get(horizontal ? "image_height" : "image_width") / n.get("image_" + axis)
            : n.get("vertical") ? (horizontal ? stack : lane_vertical_block(n, breadth - pad) + lane_dx(n))
            : horizontal ? lane_block(n, breadth) : stack;
        changed |= measured != stack;
        stack = measured;
      }
      const float used = changed ? stack : a.stacking_size;
      const Size outer = horizontal ? Size{breadth, used} : Size{used, breadth};
      position_lane_child(root, result, i, n, outer, shared);
    }
    if (!changed) {
      if (snapshot) {
        if (measured_tree.children.size() != 1) throw std::runtime_error("expected one shared snapshot");
        *snapshot = std::move(measured_tree.children.front());
      }
      break;
    }
    if (pass >= items.size()) throw std::runtime_error("lane measurements did not converge");
  }
  return result;
}

} // namespace grid_wpt
