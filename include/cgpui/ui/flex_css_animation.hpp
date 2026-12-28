#pragma once

#include "cgpui/ui/flex_css.hpp"

namespace cgpui {

struct FlexCssKeyframes {
  std::string_view property;
  std::string_view from;
  std::string_view to;
  std::string_view underlying = "initial";
  bool add_from = false;
  bool add_to = false;
  std::string_view parent;
};

// Sample one computed flex property, including extrapolation, discrete
// switching and additive composition. Empty endpoints are neutral.
[[nodiscard]] Result<std::string> interpolate_flex_css(const FlexCssKeyframes& animation,
                                                       double progress,
                                                       GridCssContext context = {});

} // namespace cgpui
