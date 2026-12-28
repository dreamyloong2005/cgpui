#include "grid_math_internal.hpp"

#include <cmath>

namespace cgpui::grid_css {

namespace {
Track breadth(Cursor& in, bool flexible) {
  if (in.take("auto")) return Track::auto_size();
  if (in.take("min-content")) return Track::min_content();
  if (in.take("max-content")) return Track::max_content();
  if (flexible && in.at(Kind::dimension) && equal(in.peek().text, "fr")) {
    if (in.peek().value < 0) in.fail("negative flex factor");
    return Track::fr(in.next().value);
  }
  return length(in);
}

} // namespace

Track length(Cursor& in) {
  if (in.at(Kind::function)) return math_length(in);
  if (in.peek().value < 0) in.fail("negative grid size");
  if (in.at(Kind::percent)) return Track::percent(in.next().value);
  if (in.at(Kind::number) && in.peek().value == 0) {
    in.next();
    return Track::px(0);
  }
  if (!in.at(Kind::dimension)) in.fail("expected a non-negative length or percentage");
  const float value = in.peek().value * px_per_unit(in);
  if (!std::isfinite(value)) in.fail("length outside supported range");
  in.next();
  return Track::px(value);
}

Track track_size(Cursor& in) {
  if (!in.at(Kind::function)) return breadth(in, true);
  if (equal(in.peek().text, "minmax")) {
    in.next();
    const auto lower = breadth(in, false);
    in.expect(',');
    const auto upper = breadth(in, true);
    in.expect(')');
    return Track::minmax(lower, upper);
  }
  if (equal(in.peek().text, "fit-content")) {
    in.next();
    auto arg = length(in);
    in.expect(')');
    arg.kind = arg.kind == Track::Kind::percentage ? Track::Kind::fit_percent : Track::Kind::fit_content;
    return arg;
  }
  return math_length(in);
}

} // namespace cgpui::grid_css
