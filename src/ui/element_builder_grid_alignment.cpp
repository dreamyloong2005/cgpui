#include "cgpui/ui/element_builder_core.hpp"

#include <utility>

namespace cgpui {

ElementBuilder ElementBuilder::justify_items(GridAlign value) && {
  ensure_grid().justify_items = value;
  ensure_grid().unsafe_justify_items = false;
  ensure_grid().legacy_justify_items = GridLegacy::none;
  return std::move(*this);
}

ElementBuilder ElementBuilder::align_items(GridAlign value) && {
  ensure_grid().align_items = value;
  ensure_grid().unsafe_align_items = false;
  return std::move(*this);
}

ElementBuilder ElementBuilder::justify_self(GridAlign value) && {
  ensure_placement().justify_self = value;
  ensure_placement().unsafe_justify_self = false;
  return std::move(*this);
}

ElementBuilder ElementBuilder::align_self(GridAlign value) && {
  ensure_placement().align_self = value;
  ensure_placement().unsafe_align_self = false;
  return std::move(*this);
}

ElementBuilder ElementBuilder::justify_content(GridDistribution value) && {
  ensure_grid().justify_content = value;
  ensure_grid().unsafe_justify_content = false;
  return std::move(*this);
}

ElementBuilder ElementBuilder::align_content(GridDistribution value) && {
  ensure_grid().align_content = value;
  ensure_grid().unsafe_align_content = false;
  return std::move(*this);
}

} // namespace cgpui
