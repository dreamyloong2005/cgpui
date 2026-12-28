#include "workspace.hpp"

#include <algorithm>
#include <cmath>
#include <tuple>
#include <utility>

namespace lab::dock {
using namespace cgpui;
namespace {
auto key(const DockDisplay& d) {
  return std::tuple{d.work.origin.x, d.work.origin.y, d.work.size.width,
                    d.work.size.height, d.units_per_pixel, d.backing_scale};
}

bool usable(const DockDisplay& display) {
  const auto [p, size] = display.work;
  const auto positive = [](float v) { return std::isfinite(v) && v > 0; };
  return std::isfinite(p.x) && std::isfinite(p.y) && positive(size.width) && positive(size.height) &&
         std::isfinite(p.x + size.width) && std::isfinite(p.y + size.height) &&
         positive(display.units_per_pixel) && positive(display.backing_scale);
}
} // namespace

std::vector<DockDisplay> Desktop::ordered_displays(const Record& main) const {
  auto next = displays(main);
  // Never sort NaNs or interpret a partially valid enumeration as a removal.
  if (!std::ranges::all_of(next, usable)) return {};
  std::ranges::sort(next, {}, key);
  return next;
}

Workspace::DisplaySample Workspace::sample_displays() {
  if (updating_) return DisplaySample::unavailable;
  outputs_current_ = false;
  const auto* main = record(dock_main);
  if (!main || !native_drop_available()) return DisplaySample::unavailable;
  auto next = desktop_.ordered_displays(*main);
  if (next.empty()) return DisplaySample::unavailable;
  outputs_current_ = true;
  if (std::ranges::equal(next, displays_, {}, key, key)) return DisplaySample::unchanged;
  displays_ = std::move(next);
  return DisplaySample::changed;
}

} // namespace lab::dock
