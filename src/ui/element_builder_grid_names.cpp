#include "cgpui/ui/element_builder_core.hpp"

#include <utility>

namespace cgpui {

ElementBuilder ElementBuilder::col_start(std::string name, int nth) && {
  auto& axis = ensure_placement().column;
  axis.start_name = std::move(name);
  axis.start = nth;
  return std::move(*this);
}

ElementBuilder ElementBuilder::col_end(std::string name, int nth) && {
  auto& axis = ensure_placement().column;
  axis.end_name = std::move(name);
  axis.end = nth;
  return std::move(*this);
}

ElementBuilder ElementBuilder::col_span(std::string name, int nth) && {
  auto& axis = ensure_placement().column;
  axis.span_name = std::move(name);
  axis.explicit_span = true;
  axis.span = nth;
  return std::move(*this);
}

ElementBuilder ElementBuilder::row_start(std::string name, int nth) && {
  auto& axis = ensure_placement().row;
  axis.start_name = std::move(name);
  axis.start = nth;
  return std::move(*this);
}

ElementBuilder ElementBuilder::row_end(std::string name, int nth) && {
  auto& axis = ensure_placement().row;
  axis.end_name = std::move(name);
  axis.end = nth;
  return std::move(*this);
}

ElementBuilder ElementBuilder::row_span(std::string name, int nth) && {
  auto& axis = ensure_placement().row;
  axis.span_name = std::move(name);
  axis.explicit_span = true;
  axis.span = nth;
  return std::move(*this);
}

} // namespace cgpui
