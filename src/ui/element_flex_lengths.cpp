#include "element_flex_lengths_internal.hpp"

#include <algorithm>
#include <cmath>

namespace cgpui::flex_detail {
namespace {

// Keep sums, products of two float inputs and tentative negative sizes in
// double precision. Round only the final, constrained content sizes.
double finite(float value, double fallback = 0) {
  return std::isfinite(value) ? value : fallback;
}

struct Target {
  double base, low, high, size;
  double factor = 0;
  double weight = 0;
  double violation = 0;
  bool frozen = false;
};

struct Space {
  double room;
  double bases = 0;
  double factors = 0;
  double weights = 0;
  double first_factor = 0;
  bool uniform = true;
};

Space measure(std::span<const Target> line, double room) {
  Space s{room};
  for (const auto& t : line) {
    if (t.frozen) {
      s.room -= t.size;
      continue;
    }
    if (s.factors == 0) s.first_factor = t.factor;
    s.uniform &= s.first_factor == t.factor;
    s.bases += t.base;
    s.factors += t.factor;
    s.weights += t.weight;
  }
  return s;
}

void distribute(std::span<Target> line, double room, bool growing) {
  auto s = measure(line, room);
  const double initial = s.room - s.bases;
  while (s.factors > 0) {
    double remaining = s.room - s.bases;
    // A partial fill uses the *original* free space and unscaled factors,
    // even after some items have been frozen at a minimum or maximum.
    const double partial = initial * s.factors;
    const bool limited = s.factors < 1 && std::abs(partial) < std::abs(remaining);
    if (limited) remaining = partial;
    const double delta = growing ? remaining : -std::abs(remaining);
    double total = 0;
    for (auto& t : line) {
      if (t.frozen) continue;
      const double share = s.weights > 0 ? t.weight / s.weights : 0;
      // With equal shrink factors this is proportional sizing. Compute
      // it directly so a small room survives cancellation of huge bases.
      const double raw = !growing && s.uniform && !limited && remaining < 0
                             ? s.room * share
                             : t.base + delta * share;
      t.size = std::clamp(raw, t.low, t.high);
      t.violation = t.size - raw;
      total += t.violation;
    }
    if (total == 0) break;
    // A nonzero sum guarantees at least one violation of the same sign.
    // Opposite violations must be recalculated from the original bases.
    for (auto& t : line) {
      if ((total > 0 && t.violation > 0) || (total < 0 && t.violation < 0))
        t.frozen = true;
    }
    s = measure(line, room);
  }
}

} // namespace

std::vector<float> resolve_lengths(std::span<const LengthItem> items, float available) {
  std::vector<Target> line;
  line.reserve(items.size());
  double extras = 0;
  double hypothetical = 0;
  for (const auto& item : items) {
    const double base = finite(item.base, finite(item.hypothetical));
    const double low = std::max(0.0, finite(item.minimum));
    const double high = std::max(low, finite(item.maximum, std::numeric_limits<float>::max()));
    const double size = std::clamp(finite(item.hypothetical, base), low, high);
    line.push_back({base, low, high, size});
    hypothetical += size;
    extras += finite(item.outer_extra);
  }

  if (std::isfinite(available)) {
    const double room = available - extras;
    const bool growing = hypothetical < room;
    for (std::size_t i = 0; i < items.size(); ++i) {
      auto& t = line[i];
      t.factor = std::max(0.0, finite(growing ? items[i].grow : items[i].shrink));
      t.frozen = t.factor == 0 || (growing ? t.base > t.size : t.base < t.size);
      t.weight = growing ? t.factor : t.factor * t.base;
    }
    distribute(line, room, growing);
  }

  std::vector<float> sizes;
  sizes.reserve(line.size());
  for (const auto& t : line) sizes.push_back(static_cast<float>(t.size));
  return sizes;
}

} // namespace cgpui::flex_detail
