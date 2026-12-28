#include "scene.hpp"

#include "cgpui/ui/style_values.hpp"

#include <array>
#include <cmath>
#include <limits>
#include <stdexcept>
#include <vector>

namespace lab::charts {
namespace {

constexpr std::size_t initial = 1'000'000;

double baseline(double x) { return 0.92 * std::sin(x / 13'200); }

double reading(std::size_t index) {
  if (index == 250'000) return 8;
  if (index >= 550'000 && index < 590'000) return std::numeric_limits<double>::quiet_NaN();
  const auto x = static_cast<double>(index);
  return baseline(x) + 0.58 * std::sin(x / 3480 + 0.9) +
      0.28 * std::sin(x / 672) + 0.16 * std::sin(x / 95);
}

} // namespace

bool Scene::append_signal(std::size_t count) {
  const auto first = signal.size();
  std::vector<cgpui::charts::Sample> points;
  points.reserve(count);
  for (std::size_t i = first; i < first + count; ++i)
    points.push_back({static_cast<double>(i), reading(i)});
  return signal.append(points);
}

Scene::Scene() {
  std::array<cgpui::charts::Sample, 129> anchors;
  for (std::size_t i = 0; i < anchors.size(); ++i) {
    const auto x = static_cast<double>(i * (initial - 1) / (anchors.size() - 1));
    anchors[i] = {x, baseline(x)};
  }
  if (!append_signal(initial) || !reference.append(anchors) ||
      !chart.add(signal, "Signal", cgpui::rgb(27, 119, 232)) ||
      !chart.add(reference, "Reference", cgpui::rgb(225, 118, 33), cgpui::charts::Kind::line, false))
    throw std::logic_error("Invalid chart demo series");
}

} // namespace lab::charts
