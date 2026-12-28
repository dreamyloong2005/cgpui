#pragma once

#include "element_grid_host_layers_internal.hpp"

#include <map>
#include <memory>
#include <span>
#include <vector>

namespace cgpui {
class FlexElement;

namespace flex_detail {

class Layers {
 public:
  using Pass = grid_detail::Traversal;
  Layers(const FlexElement&, Pass);
  Layers(const StyledElement&, Pass);
  ~Layers();
  Layers(const Layers&) = delete;
  Layers& operator=(const Layers&) = delete;

  static const Layers* active(Pass);
  bool promoted(const Element* parent, const Element* child) const;
  std::span<Element* const> after(const Element* owner, const Element* item) const;
  int order(const Element* owner, const Element* child) const;

 private:
  static bool isolates(const Element& element);
  void collect(const Element& item, const Element& parent);
  void activate();
  struct Index {
    std::map<const Element*, std::vector<Element*>> layers;
    std::map<const Element*, std::pair<const Element*, int>> sources;
  };
  const Element& owner_;
  Pass pass_;
  const Layers* previous_ = nullptr;
  std::unique_ptr<Index> index_;
};

} // namespace flex_detail
} // namespace cgpui
