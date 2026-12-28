#include "cgpui/charts/scale.hpp"

#include <algorithm>
#include <cmath>
#include <iostream>
#include <limits>
#include <random>

#define CHECK(...) do { if (!(__VA_ARGS__)) { std::cerr << __LINE__ << ": " #__VA_ARGS__ "\n"; return 1; } } while (false)

namespace {
using namespace cgpui::charts;
constexpr double big = std::numeric_limits<double>::max();
constexpr double tiny = std::numeric_limits<double>::denorm_min();
constexpr double infinity = std::numeric_limits<double>::infinity();
constexpr double invalid = std::numeric_limits<double>::quiet_NaN();

bool near(double a, double b) {
  return std::abs(a - b) <= 1e-12 * std::max({1.0, std::abs(a), std::abs(b)});
}

bool inside(Range r, Range outer) {
  return outer.low <= r.low && r.low < r.high && r.high <= outer.high;
}
} // namespace

int main() {
  const Scale scale({3, -2});
  CHECK(scale.domain() == Range{-2, 3});
  CHECK(scale.unit(-7) == -1 && scale.unit(8) == 2);
  CHECK(scale.value(-1) == -7 && scale.value(2) == 8);
  for (double n : {-5.2, -1.0, 0.25, 1.0, 4.7}) CHECK(near(scale.value(scale.unit(n)), n));
  CHECK(scale.unit(invalid) == 0 && scale.value(infinity) == -2);
  CHECK(Scale({invalid, 3}).domain() == Range{} && Scale({3, infinity}).domain() == Range{});
  CHECK(scale.ticks(0).empty() && scale.ticks(1) == std::vector<double>{0.5});
  CHECK(scale.ticks(6) == std::vector<double>{-2, -1, 0, 1, 2, 3});
  CHECK(Scale({0, 10}).ticks(6) == std::vector<double>{0, 2, 4, 6, 8, 10});
  CHECK(Scale({0, 25}).ticks(6) == std::vector<double>{0, 5, 10, 15, 20, 25});
  CHECK(tick_label(-0.0, 0.1) == "0" && tick_label(invalid, 2).empty());
  CHECK(tick_label(0.1 + 0.2, 0.1) == "0.3" && tick_label(-1.25, 0.25) == "-1.25");
  CHECK(tick_label(1e250, 1e249).size() < 12 && tick_label(1e-220, 1e-222).size() < 12);
  CHECK(tick_label(big, 1) != tick_label(std::nextafter(big, 0), 1));

  for (double constant : {0.0, 150.0, -100.0, big, -big, tiny, -tiny}) {
    const auto r = Scale({constant, constant}).domain();
    CHECK(inside(r, {-big, big}) && r.low <= constant && constant <= r.high);
  }
  CHECK(Scale({-big, big}).unit(0) == 0.5 && Scale({-big, big}).value(0.5) == 0);
  const Range domains[] = {{-big, big}, {tiny, 8 * tiny}, {-tiny, tiny}, {0, 1},
      {std::nextafter(big, 0), big}, {1e15, 1e15 + 1}, {1e-301, 2e-301}, {-big, -big / 2}};
  for (auto domain : domains) {
    const Scale axis(domain);
    CHECK(axis.unit(domain.low) == 0 && axis.unit(domain.high) == 1);
    CHECK(axis.value(0) == domain.low && axis.value(1) == domain.high);
    for (double x : {-big, -1.0, 0.0, 0.5, 1.0, big, invalid, infinity}) {
      CHECK(std::isfinite(axis.unit(x)) && std::isfinite(axis.value(x)));
    }
    for (std::size_t target : {std::size_t{2}, std::size_t{9}, std::size_t{1000000}}) {
      const auto ticks = axis.ticks(target);
      CHECK(ticks.size() >= 2 && ticks.size() <= 260);
      CHECK(ticks.front() >= domain.low && ticks.back() <= domain.high);
      for (std::size_t i = 1; i < ticks.size(); ++i) CHECK(ticks[i - 1] < ticks[i]);
    }
  }

  Viewport view;
  view.set_domain({0, 100});
  CHECK(!view.reset() && !view.pan(1) && !view.zoom(0.5));
  CHECK(view.zoom(2, 0.25) && view.visible() == Range{12.5, 62.5});
  CHECK(Scale(view.visible()).value(0.25) == 25);
  CHECK(view.pan(0.25) && view.visible() == Range{25, 75});
  view.set_domain({0, 200});
  CHECK(view.visible() == Range{25, 75});
  CHECK(view.pan(big) && view.visible() == Range{150, 200} && !view.pan(1));
  view.set_domain({0, 240});
  CHECK(view.visible() == Range{190, 240});
  CHECK(view.show({-60, -20}) && view.visible() == Range{0, 40});
  CHECK(view.show({230, 245}) && view.visible() == Range{225, 240});
  CHECK(!view.show({1, 1}) && !view.show({1, -2}) && !view.show({invalid, 3}));
  CHECK(!view.zoom(0) && !view.zoom(-1) && !view.zoom(1) && !view.zoom(2, 2));
  CHECK(!view.zoom(2, invalid) && !view.zoom(infinity) && !view.pan(infinity));
  CHECK(view.visible() == Range{225, 240});
  CHECK(view.zoom(tiny) && view.visible() == view.domain());
  view.set_domain({100, 120});
  CHECK(view.visible() == Range{100, 120} && view.zoom(2, 1));
  view.set_domain({50, 200}, true);
  CHECK(view.visible() == Range{50, 200});
  CHECK(view.show({60, 70}));
  view.set_domain({100, 250});
  CHECK(view.visible() == Range{100, 110});
  view.set_domain({0, 5});
  CHECK(view.visible() == view.domain());
  view.set_domain({1, std::nextafter(1.0, 2.0)}, true);
  CHECK(!view.zoom(100) && view.visible() == view.domain());
  view.set_domain({-big, big}, true);
  CHECK(view.zoom(2) && view.visible() == Range{-big / 2, big / 2});
  CHECK(view.zoom(0.5) && view.visible() == view.domain());

  std::mt19937 rng(4567);
  for (auto domain : domains) {
    view.set_domain(domain, true);
    for (int i = 0; i < 1000; ++i) {
      const auto before = view.visible();
      const auto changed = (rng() % 2) ? view.zoom(0.1 + rng() % 200 / 100., rng() % 101 / 100.)
                                      : view.pan((static_cast<int>(rng() % 201) - 100) / 100.);
      CHECK(inside(view.visible(), domain) && changed == (before != view.visible()));
    }
  }
  return 0;
}
