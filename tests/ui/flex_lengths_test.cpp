#include "element_flex_lengths_internal.hpp"

#include <algorithm>
#include <cmath>
#include <initializer_list>
#include <iostream>
#include <limits>
#include <stdexcept>

namespace {
using cgpui::flex_detail::LengthItem;
using cgpui::flex_detail::resolve_lengths;

void check(const char* name, float available, std::initializer_list<LengthItem> items,
           std::initializer_list<float> expected) {
  const auto sizes = resolve_lengths(items, available);
  if (sizes.size() != expected.size()) throw std::runtime_error(name);
  std::size_t index = 0;
  for (const float want : expected) {
    const float got = sizes[index++];
    if (!std::isfinite(got) || got < 0 || std::abs(got - want) > 1e-6F * std::max(want, 1.F)) {
      std::cerr << name << " item " << index << ": expected " << want << ", got " << got << '\n';
      throw std::runtime_error(name);
    }
  }
}

void factors() {
  // A 42px column with a 2px gap. The scaled shrink weights are 30:60, not 1:3.
  check("weighted shrink", 40, {{.base=30, .hypothetical=30},
        {.base=20, .hypothetical=20, .shrink=3}}, {80.F / 3, 40.F / 3});
  check("outer sizes excluded from weights", 180, {{.base=100, .hypothetical=100, .outer_extra=30},
        {.base=100, .hypothetical=100}}, {75, 75});
  check("fractional growth", 100, {{.base=20, .hypothetical=20, .grow=.5F}}, {60});
  check("fractional shrink", 20, {{.base=100, .hypothetical=100, .shrink=.25F}}, {80});
  check("zero factor freezes at hypothetical", 80,
        {{.base=10, .hypothetical=20, .minimum=20}, {.grow=1}}, {20, 60});
  check("subpixels", 1, {{.grow=1}, {.grow=2}}, {1.F / 3, 2.F / 3});
}

void freezing() {
  check("choose growth by hypothetical sum", 100,
        {{.base=120, .hypothetical=20, .maximum=20, .grow=1},
         {.base=20, .hypothetical=20, .grow=.25F}}, {20, 35});
  check("choose shrink by hypothetical sum", 100,
        {{.hypothetical=80, .minimum=80, .grow=1},
         {.base=80, .hypothetical=80, .grow=1}}, {80, 20});
  check("negative total freezes only max", 100,
        {{.hypothetical=60, .minimum=60, .grow=1}, {.maximum=10, .grow=1}}, {90, 10});
  check("positive total freezes only min", 100,
        {{.hypothetical=90, .minimum=90, .grow=1}, {.maximum=40, .grow=1}}, {90, 10});
  check("balanced violations", 100,
        {{.hypothetical=80, .minimum=80, .grow=1}, {.maximum=20, .grow=1}}, {80, 20});
  check("repeated redistribution", 120,
        {{.maximum=10, .grow=1}, {.maximum=50, .grow=1}, {.grow=1}}, {10, 50, 60});
  check("original free space after max", 100, {{.maximum=10, .grow=.5F}, {.grow=.5F}}, {10, 50});
  check("original free space after min", 100,
        {{.base=100, .hypothetical=100, .minimum=90, .shrink=.25F},
         {.base=100, .hypothetical=100, .shrink=.25F}}, {90, 75});
  check("content floor redistributes", 20,
        {{.base=10, .hypothetical=10, .shrink=10}, {.base=90, .hypothetical=90}}, {0, 20});
  check("minimum beats maximum", 40, {{.base=45, .hypothetical=50, .minimum=50, .maximum=30}}, {50});
}

void bounds() {
  check("empty line", 50, {}, {});
  check("signed base", 80, {{.base=-10, .outer_extra=10, .grow=1}, {.grow=1}}, {30, 40});
  check("negative margins and excess gaps", -10,
        {{.base=100, .hypothetical=100, .outer_extra=-50}}, {40});
  check("zero scaled sum", -5, {{}, {}}, {0, 0});
  check("negative room", -5, {{.base=30, .hypothetical=30, .minimum=10}}, {10});

  constexpr float inf = std::numeric_limits<float>::infinity();
  constexpr float nan = std::numeric_limits<float>::quiet_NaN();
  constexpr float big = std::numeric_limits<float>::max();
  check("unconstrained", inf, {{.base=20, .hypothetical=30, .minimum=30, .grow=1}}, {30});
  check("invalid constraint", nan, {{.base=20, .hypothetical=nan}}, {20});
  check("invalid factors", 100, {{.base=nan, .hypothetical=20, .grow=inf},
        {.grow=-1}, {.outer_extra=nan, .grow=1}}, {20, 0, 80});
  check("weights exceed float", 100,
        {{.base=big, .hypothetical=big, .shrink=big},
         {.base=big, .hypothetical=big, .shrink=big}}, {50, 50});
  check("growth exceeds float", big, {{.outer_extra=-big, .grow=big}}, {big});
}
} // namespace

int main() {
  try {
    factors();
    freezing();
    bounds();
  } catch (const std::exception& e) {
    std::cerr << e.what() << '\n';
    return 1;
  }
}
