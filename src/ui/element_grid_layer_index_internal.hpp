#pragma once

#include "element_grid_host_layers_internal.hpp"

#include <map>
#include <set>
#include <vector>

namespace cgpui::grid_detail {

bool exports_anchor(const StyledElement& box, const Element& child);

struct HostLayers::Layers {
  struct Source {
    const Element* parent;
    int order;
  };
  std::map<const Element*, std::vector<Element*>> by_host;
  std::map<const Element*, Source> sources;
  std::set<const StyledElement*> contexts;
  std::map<const Element*, Rect> clips;
  bool separate_overflow = false;
};

// CSS 2 §11.1.1: an absolute descendant ignores overflow clips between
// it and its containing block. Keep that chain separate from flow clips.
struct LayerClips {
  std::optional<Rect> flow, containing;
  void enter(const StyledElement& box, bool establishes);
  LayerClips descend(const Element& child, bool anchor, std::optional<Rect> outer) const;
};

} // namespace cgpui::grid_detail
