#include "grid_test_support.hpp"

#include <iostream>

namespace {
using namespace cgpui;
int failures = 0;

// §7.2.3.2. An exact fit is both the largest count that avoids
// overflow and the smallest that satisfies a minimum.
void exact(std::string_view list, std::size_t count) {
  for (bool columns : {true, false}) {
    const auto property = columns ? "grid-template-columns:" : "grid-template-rows:";
    const auto css = property + std::string(list);
    const auto spec = parse_grid_template(css).value();
    for (bool minimum : {false, true}) {
      Style style;
      (minimum ? style.min_size : style.preferred_size) = {100, 100};
      const auto result = GridElement(spec, {.base = style}).layout_grid({});
      const auto actual = (columns ? result.columns : result.rows).sizes.size();
      if (actual == count) continue;
      std::cerr << css << (minimum ? " min" : " preferred") << ": expected " << count
                << " tracks, got " << actual << '\n';
      ++failures;
    }
  }
}
} // namespace

int main() {
  exact("repeat(auto-fill,1.1px 3.9px)", 40);
  exact("repeat(auto-fit,1.4px 3.6px)", 40);
  exact("repeat(auto-fill,1.6% 3.4%)", 40);
  exact("repeat(auto-fit,max(1.1%,1px) min(3.9%,4px))", 40);
  exact("1.7px repeat(auto-fill,8.3px 1.7px) 8.3px", 20);
  exact("0px repeat(auto-fill,8.3px);gap:1.7px", 11);
  exact("0px repeat(auto-fill,8.3%);gap:min(1.7%,2px)", 11);
  exact("1.137px repeat(auto-fill,18.863px 1.137px) 18.863px", 10);
  exact("repeat(2,1.411px) repeat(auto-fill,18.589px) 60px", 5);
  exact("repeat(auto-fill,1.0137%) repeat(5,18.9863%)", 10);
  exact("repeat(auto-fill,1.0137px) 79.726px", 21);
  exact("repeat(auto-fill,calc(1.7% * 0.6) 18.98px)", 10);
  exact("repeat(auto-fill,calc(100% / 3))", 3);
  exact("repeat(auto-fill,calc(max(100%,1px) / 7))", 7);
  exact("repeat(auto-fill,calc(max(100%,1px) * 0.1))", 10);
  exact("repeat(auto-fill,calc(max(1%,1px) * 1.1) 23.9px)", 8);
  exact("repeat(auto-fill,calc(max(10.1%,1px) * 0.1) 23.99px)", 8);
  exact("repeat(auto-fill,calc(max(13.2%,1px) / max(1.5%,0px) * 1px) 1.2px)", 20);
  exact("repeat(auto-fill,calc(max(100%,1px) * (0.1 + sign(1% - 1px))))", 10);
  exact("repeat(auto-fill,round(up,max(100%,1px) * 0.2,10px))", 5);
  exact("repeat(auto-fill,round(up,max(100%,1px) / 3,100% / 9))", 3);
  return failures != 0;
}
