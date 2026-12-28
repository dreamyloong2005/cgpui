#pragma once

#include "flex_wpt_css.hpp"
#include <cmath>

namespace flex_wpt::manual_detail {

// CSS Transitions and Animations both default to ease: cubic-bezier(.25,.1,.25,1).
inline double ease(double x) {
  if (x == 0 || x == 1) return x;
  const auto curve = [](double t, double a, double b) {
    return 3 * (1-t) * t * ((1-t)*a + t*b) + t*t*t;
  };
  double lo = 0, hi = 1;
  for (int i = 0; i < 48; ++i) {
    const auto mid = (lo + hi) / 2;
    if (curve(mid, .25, .25) < x) lo = mid;
    else hi = mid;
  }
  return curve((lo + hi) / 2, .1, 1);
}

struct Track {
  std::string name, from, to;
};

inline std::vector<Track> tracks(const std::string& initial, const std::string& property,
                                 const std::string& value) {
  using namespace cgpui;
  const auto final = property + ":" + value;
  std::vector<Track> result;
  for (const auto& key : css_detail::checked(flex_css_longhands(final))) {
    auto start = css_detail::checked(flex_css_value(initial, key, {}, true));
    auto end = css_detail::checked(flex_css_value(final, key, {}, true));
    if (start.empty() || end.empty()) throw std::runtime_error("missing CSS endpoint");
    result.push_back({key, start, end});
  }
  if (result.empty()) throw std::runtime_error("no transition longhands");
  return result;
}

inline std::string sample(const std::vector<Track>& tracks, double progress) {
  std::string css;
  for (const auto& t : tracks) {
    auto v = css_detail::checked(cgpui::interpolate_flex_css({t.name, t.from, t.to}, progress));
    css += t.name + ":" + v + ";";
  }
  return css;
}

} // namespace flex_wpt::manual_detail
