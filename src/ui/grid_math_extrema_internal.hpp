#pragma once

#include "grid_css_internal.hpp"
#include "grid_css_math_sum_internal.hpp"
#include "grid_math_value_internal.hpp"

namespace cgpui::grid_css {

MathValue extremum(Cursor& in, bool minimum, std::span<MathValue> args);
MathSum extremum(Cursor& in, bool minimum, std::span<MathSum> args);

template<class Read>
auto read_extremum(Cursor& in, bool minimum, Read read) {
  std::vector<decltype(read())> args;
  do { args.push_back(read()); } while (in.accept(','));
  in.expect(')');
  return extremum(in, minimum, std::span(args));
}

} // namespace cgpui::grid_css
