#include "grid_css_baseline_internal.hpp"

namespace cgpui::grid_css {

GridContentBaseline baseline_position(Cursor& in) {
  // CSS Align §4.2: [ first | last ]? && baseline permits either order.
  using B = GridContentBaseline;
  const bool baseline = in.take("baseline");
  if (!in.is("first") && !in.is("last")) return baseline ? B::first : B::none;

  // The three-keyword place-items/self form has two possible splits.
  // Prefer canonical order (baseline | last baseline), so CSSOM can
  // round-trip either axis. Four keywords require two full components.
  const auto tail = in.remaining();
  if (baseline && tail.size() == 2 && tail.back().kind == Kind::ident &&
      equal(tail.back().text, "baseline")) return B::first;

  const bool last = equal(in.next().text, "last");
  if (!baseline && !in.take("baseline")) in.fail("expected baseline");
  return last ? B::last : B::first;
}

} // namespace cgpui::grid_css
