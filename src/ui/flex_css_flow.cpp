#include "flex_css_internal.hpp"

#include <algorithm>
#include <cmath>
#include <limits>

namespace cgpui::flex_css {
namespace {

std::string wrapping(Cursor& in) {
  if (in.take("nowrap")) return "nowrap";
  const bool before = in.take("balance");
  const bool reversed = in.take("wrap-reverse");
  const bool wraps = reversed || in.take("wrap");
  if (!before && !wraps) in.fail("expected flex wrap");
  if (before || in.take("balance")) return reversed ? "wrap-reverse balance" : "balance";
  return reversed ? "wrap-reverse" : "wrap";
}

} // namespace

void flow(std::string_view name, Cursor& in, Block& out) {
  bool needs_direction = name != "flex-wrap", needs_wrap = name != "flex-direction";
  if (name == "flex-flow") {
    out.set(direction, in, "row");
    out.set(wrap, in, "nowrap");
  }
  while (!in.empty()) {
    if (needs_direction && (in.is("row") || in.is("row-reverse") ||
                            in.is("column") || in.is("column-reverse"))) {
      out.set(direction, in, lower(in.next().text));
      needs_direction = false;
    } else if (needs_wrap) {
      out.set(wrap, in, wrapping(in));
      needs_wrap = false;
    } else in.fail("invalid flex flow");
  }
}

void lines(Cursor& in, Block& out) {
  if (!in.at(Kind::function)) {
    const int n = in.integer();
    if (n < 1) in.fail("line count must be positive");
    return out.set(line_count, in, std::to_string(n));
  }
  auto source = in;
  const auto function = lower(source.next().text);
  if (function == "calc" && source.take("nan")) {
    source.expect(')');
    in = source;
    return out.set(line_count, in, out.computed ? "1" : "calc(NaN)");
  }
  if (function == "round") {
    std::string mode;
    if (source.is("up") || source.is("down") || source.is("nearest") || source.is("to-zero")) {
      mode = lower(source.next().text);
      source.expect(',');
    }
    const auto value = source.at(Kind::number) ? source.next().value : grid_css::math_number(source);
    source.expect(')');
    in = source;
    auto rounded = mode == "up" ? std::ceil(value) : mode == "down" ? std::floor(value)
        : mode == "to-zero" ? std::trunc(value) : std::floor(value + .5F);
    const auto n = static_cast<int>(std::clamp<double>(rounded, 1, std::numeric_limits<int>::max()));
    auto specified = "round(" + (mode.empty() ? "" : mode + ", ") + number(value) + ")";
    return out.set(line_count, in, out.computed ? std::to_string(n) : specified);
  }
  source = in;
  const int n = std::max(1, in.integer());
  out.set(line_count, in, out.computed ? std::to_string(n) : expression_text(source));
}

} // namespace cgpui::flex_css
