#pragma once

#include "flex_wpt_boxes.hpp"

namespace flex_wpt {

// An image with no src has a CSS box and background but no decoded pixels.
// Read paint fields before construction: ImageElement owns its base style.
struct StackBox {
  Box box;
  std::vector<StackBox> children;

  static StackBox read(std::istream& in, int depth = 0) {
    if (depth > 2) throw std::runtime_error("unexpected stack depth");
    int count;
    StackBox group{read_box(in, 0, depth, count)};
    if (count > 16 || (depth == 0 && group.box.flex)) throw std::runtime_error("unexpected stack owner");
    for (int i = 0; i < count; ++i) group.children.push_back(read(in, depth+1));
    return group;
  }

  cgpui::AnyElement build(std::istream& in) {
    using namespace cgpui;
    int rgb, level, positioned, clip;
    if (!(in >> rgb >> level >> positioned >> clip) || rgb < -1 || rgb > 0xffffff ||
        positioned < 0 || positioned > 2 || clip)
      throw std::runtime_error("invalid stack paint fields");
    if (rgb >= 0)
      box.style.background_color = Color{(rgb >> 16) / 255.f, ((rgb >> 8) & 255) / 255.f, (rgb & 255) / 255.f, 1};
    box.style.z_index = level;
    box.placement.stack_level_zero = positioned != 0;
    AnyElement node;
    if (box.flex) {
      auto row = std::make_unique<FlexElement>(box.css);
      row->set_box_style(box.style);
      for (auto& child : children) row->append_child(child.build(in));
      node = std::move(row);
    } else if (box.form.pending_image) {
      if (!children.empty()) throw std::runtime_error("image cannot contain children");
      node = std::make_unique<ImageElement>(ImageElementKind::image, image_source(ImageAssetDescriptor{}),
                                             StyleState{.base=box.style});
    } else {
      auto block = std::make_unique<StyledElement>(box.style);
      for (auto& child : children) block->children().push_back(child.build(in));
      node = std::move(block);
    }
    apply_box(*node, box);
    node->set_z_index(level);
    return node;
  }
};

} // namespace flex_wpt
