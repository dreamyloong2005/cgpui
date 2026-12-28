#include "progress.hpp"

#include <algorithm>

namespace lab {
using namespace cgpui;

void Progress::arrange(Size viewport, float gap) {
  const float x = viewport.width / 2;
  const float y = viewport.height / 2;
  bar_ = {{x - 50, y - 24}, {100, 20}};
  const float top = y + 18 + gap;
  const float available = std::max(1.f, viewport.width - 48.f);
  const bool slider = layout_.slider != ProgressKey::none;
  const bool number = layout_.number != ProgressKey::none;
  const bool pair = slider && number;
  const bool row = pair && !layout_.column;
  const float space = row ? std::min(layout_.gap, available / 4) : 0;
  const float field = number ? std::min(64.f, row ? (available - space) / 2 : available) : 0;
  const float width = slider ? std::min(layout_.slider_width, available - (row ? field + space : 0)) : 0;
  const float total = row ? width + space + field : std::max({width, field, 1.f});
  const float step = pair && layout_.column ? 24 + layout_.gap : 0;
  controls_ = {{x - total / 2, top}, {total, 24 + step}};
  const auto bounds = [&](float w, bool second) {
    const float left = row ? controls_.origin.x + (second ? total - w : 0) : x - w / 2;
    return Rect{{left, top + (second ? step : 0)}, {w, 24}};
  };
  track_ = bounds(width, layout_.number_first);
  number_ = bounds(field, !layout_.number_first);
}

} // namespace lab
