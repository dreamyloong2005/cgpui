#include "flex_css_internal.hpp"

#include <algorithm>
#include <limits>

namespace cgpui::flex_css {
namespace {

bool is_factor(const Cursor& source) {
  if (source.at(Kind::number)) return true;
  if (!source.at(Kind::function)) return false;
  auto in = source;
  if (grid_css::equal(in.peek().text, "calc")) {
    in.next();
    if (in.is("infinity") || in.is("-infinity")) return true;
  }
  in = source;
  try {
    (void)grid_css::math_number(in);
    return true;
  } catch (const Failure&) {
    return false; // A length-valued calculation is a possible flex basis.
  }
}

std::string factor(Cursor& in, bool computed) {
  if (in.at(Kind::number)) {
    if (in.peek().value < 0) in.fail("negative flex factor");
    return number(in.next().value);
  }
  auto source = in;
  if (in.at(Kind::function) && grid_css::equal(in.peek().text, "calc")) {
    auto probe = in;
    probe.next();
    if (probe.is("infinity") || probe.is("-infinity")) {
      const bool negative = probe.is("-infinity");
      probe.next();
      probe.expect(')');
      in = probe;
      if (!computed) return negative ? "calc(-infinity)" : "calc(infinity)";
      return negative ? "0" : number(std::numeric_limits<float>::max());
    }
  }
  const float value = grid_css::math_number(in);
  return computed ? number(std::max(0.F, value)) : expression_text(source);
}

} // namespace

void flexibility(std::string_view name, Cursor& in, Block& out) {
  if (name == "flex-basis") return out.set(basis, in, basis_text(in, out.computed));
  if (name == "flex-grow" || name == "flex-shrink")
    return out.set(name == "flex-grow" ? grow : shrink, in, factor(in, out.computed));

  // §7.1: [ <grow> <shrink>? || <basis> ]. An untyped zero is a
  // factor unless there are already two factors. Missing basis is 0%.
  std::string g = "1", s = "1", b = "0%";
  if (in.take("none")) {
    g = s = "0";
    b = "auto";
  } else {
    const bool basis_first = !is_factor(in);
    if (basis_first) b = basis_text(in, out.computed);
    if (!in.empty()) {
      g = factor(in, out.computed);
      if (is_factor(in)) s = factor(in, out.computed);
    }
    if (!basis_first && !in.empty()) b = basis_text(in, out.computed);
  }
  out.set(grow, in, g);
  out.set(shrink, in, s);
  out.set(basis, in, b);
}

} // namespace cgpui::flex_css
