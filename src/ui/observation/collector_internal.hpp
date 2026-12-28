#pragma once

#include "cgpui/ui/observation/observer.hpp"
#include "sink_internal.hpp"

#include <unordered_map>

namespace cgpui::detail {

using FrameTags = std::unordered_map<std::uint64_t, std::string>;
class GridTrace;
class FlexTrace;

class NodeCollector {
 public:
  NodeCollector(FrameSample& frame, ObservationLimits limits, const FrameTags& tags,
                GridTrace* grids, FlexTrace* flexes);
  [[nodiscard]] bool collect(const ObservationSource& source);

 private:
  using Parent = std::optional<std::size_t>;
  bool append(NodeSample node, std::size_t depth);
  bool dynamic_node(const Element& element, const ElementTree* tree,
                    Parent parent, std::size_t depth);
  bool owned_children(const Element& element, std::size_t parent, std::size_t depth);
  bool static_node(const StaticElementTreeView& tree, ElementId id,
                   Parent parent, std::size_t depth);

  FrameSample& frame_;
  ObservationLimits limits_;
  const FrameTags& tags_;
  GridTrace* grids_;
  FlexTrace* flexes_;
};

} // namespace cgpui::detail
