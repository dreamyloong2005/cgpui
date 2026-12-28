#include "grid_css_value_internal.hpp"

#include <algorithm>

namespace cgpui::grid_css {
namespace {

float component(Cursor& in) {
  if (in.at(Kind::function)) return std::max(0.0F, math_number(in));
  if (!in.at(Kind::number) || in.peek().value < 0)
    in.fail("expected non-negative aspect ratio component");
  return in.next().value;
}

} // namespace

std::optional<GridAspectRatio> ratio(Cursor& in) {
  GridAspectRatio result;
  result.prefer_natural = in.take("auto");
  if (result.prefer_natural && in.empty()) return {};
  result.width = component(in);
  if (in.accept('/')) result.height = component(in);
  if (!result.prefer_natural) result.prefer_natural = in.take("auto");
  return result;
}

std::string ratio_text(GridAspectRatio ratio) {
  return (ratio.prefer_natural ? "auto " : "") +
         number(ratio.width) + " / " + number(ratio.height);
}

std::string ratio_value(Cursor& in, bool computed) {
  if (computed) {
    const auto value = ratio(in);
    return value ? ratio_text(*value) : "auto";
  }
  const bool natural = in.take("auto");
  if (in.empty()) return "auto";
  const auto part = [&] {
    return in.at(Kind::function) ? math_text(in) : number(in.next().value);
  };
  const auto width = part();
  const auto height = in.accept('/') ? part() : "1";
  return (natural || in.take("auto") ? "auto " : "") + width + " / " + height;
}

} // namespace cgpui::grid_css
