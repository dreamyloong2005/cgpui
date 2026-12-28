#pragma once

#include "element_grid_model_internal.hpp"

#include <array>
#include <map>

namespace cgpui::grid_detail {

// Only numeric contributions are memoized. Descendant geometry and
// baselines belong to the final layout, not to an intrinsic probe.
class ProbeCache {
 public:
  explicit ProbeCache(const ProbeCache* parent);
  bool measure(const GridTemplate& t, Item& item, LayoutInput input, bool width,
               float basis, float& minimum);

 private:
  struct Entry {
    bool width;
    std::array<float, 6> constraints;
    Size size;
    float minimum;
  };
  using Entries = std::map<const GridElement*, std::vector<Entry>>;
  Entries owned_;
  Entries* entries_;
};

} // namespace cgpui::grid_detail
