#include "cgpui/ui/flex_css_animation.hpp"
#include "flex_css_internal.hpp"

#include <algorithm>
#include <charconv>
#include <cmath>
#include <limits>

namespace cgpui {
namespace {

using namespace flex_css;

double scalar(std::string_view text) {
  double result = 0;
  if (std::from_chars(text.data(), text.data() + text.size(), result).ec != std::errc{})
    throw Failure{0, "invalid numeric keyframe"};
  return result;
}

float bounded(double number) {
  constexpr auto limit = std::numeric_limits<float>::max();
  return static_cast<float>(std::clamp<double>(number, -limit, limit));
}

std::string sample(Field field, const FlexCssKeyframes& animation, double t, GridCssContext context,
                   const Block& parent, const std::string& prop) {
  const auto get = [&](std::string_view input) {
    return keyframe(prop + ":" + std::string(input), context, parent, field);
  };
  const auto underlying = get(animation.underlying);
  const auto from = animation.from.empty() ? underlying : get(animation.from);
  const auto to = animation.to.empty() ? underlying : get(animation.to);
  const bool add_from = !animation.from.empty() && animation.add_from;
  const bool add_to = !animation.to.empty() && animation.add_to;
  if (field == grow || field == shrink || field == order) {
    const auto a = scalar(from) + (add_from ? scalar(underlying) : 0);
    const auto b = scalar(to) + (add_to ? scalar(underlying) : 0);
    const auto value = std::lerp(a, b, t);
    if (field == order)
      return std::to_string(static_cast<int>(std::clamp(std::floor(value + .5),
          double(std::numeric_limits<int>::min()), double(std::numeric_limits<int>::max()))));
    return number(std::max(0.F, bounded(value)));
  }
  if (field == basis || field == row_gap || field == column_gap)
    return sample_size(underlying, from, to, add_from, add_to, t, field != basis);
  return t < .5 ? from : to;
}

} // namespace

Result<std::string> interpolate_flex_css(const FlexCssKeyframes& animation, double t,
                                         GridCssContext context) {
  try {
    if (!std::isfinite(t)) throw Failure{0, "invalid progress"};
    const auto prop = canonical(animation.property);
    const auto fields = expand(prop);
    auto parent = parse(animation.parent, context, true);
    if (!parent) return std::unexpected(std::move(parent.error()));
    // Shorthands animate their longhands independently: a discrete
    // auto/length basis must not stop grow or shrink interpolating.
    Block values{.computed = true};
    for (auto field : fields)
      values.fields[field].value = sample(field, animation, t, context, *parent, prop);
    return values.read(fields);
  } catch (const Failure& error) {
    return std::unexpected(invalid(error));
  }
}

} // namespace cgpui
