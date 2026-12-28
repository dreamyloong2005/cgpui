#include "element_flex_balance_internal.hpp"
#include "element_flex_css_internal.hpp"

#include <algorithm>
#include <cmath>
#include <limits>
#include <utility>

namespace cgpui::flex_detail {
namespace {

// A bounded fallback for unusually large searches: split existing lines
// without changing the requested count, capacity, or the item sequence.
void split(std::vector<Line>& lines, std::size_t count) {
  if (lines.size() == count) return;
  std::vector<Line> result;
  result.reserve(count);
  auto extra = count - lines.size();
  for (const auto& line : lines) {
    const auto cuts = std::min(extra, line.end - line.begin - 1);
    result.push_back({line.begin, line.end - cuts});
    for (auto i = line.end - cuts; i < line.end; ++i) result.push_back({i, i + 1});
    extra -= cuts;
  }
  lines = std::move(result);
}

// Flexbox 2 §9.7. For fixed line count the total length is constant, so
// minimizing sum((capacity - length)^2) is equivalent to minimizing the sum
// of squared lengths. Adding a trailing gap to *every* line is also constant.
struct Search {
  std::span<const double> prefix;
  double limit;
  std::span<const double> tail;
  std::span<double> cost;
  std::size_t first;
  std::span<std::size_t> cuts;

  // Squared differences of nondecreasing prefix sums are Monge: as the
  // first item moves right, the best break cannot move left. Bisect the
  // rows, bounding both subproblems by the middle row's optimal break.
  bool solve(std::size_t left, std::size_t right, std::size_t low, std::size_t high) const {
    if (left >= right) return true;
    const auto i = left + (right - left) / 2;
    auto best = std::numeric_limits<double>::infinity();
    std::size_t cut = 0;
    for (auto j = std::max(low, i + 1); j <= high; ++j) {
      const double length = prefix[j] - prefix[i];
      if (j > i + 1 && length > limit) break;
      const double value = length * length + tail[j];
      // Solve suffixes first: a tie always takes the longest first
      // sequence, including any zero-size items which can stay on it.
      if (value <= best) {
        best = value;
        cut = j;
      }
    }
    if (!std::isfinite(best)) return false;
    cost[i] = best;
    cuts[i - first] = cut;
    return solve(left, i, low, cut) && solve(i + 1, right, cut, high);
  }
};

bool optimize(std::span<const double> sizes, double gap, double capacity,
              std::size_t count, std::vector<Line>& lines) {
  const auto n = sizes.size();
  std::size_t budget = 1024 * 1024;
  if (count > budget) return false;
  const double limit = capacity + gap;
  std::vector<double> prefix(n + 1), cost(n + 1), tail(n + 1);
  for (std::size_t i = 0; i < n; ++i) prefix[i + 1] = prefix[i] + sizes[i] + gap;
  struct Layer {
    std::size_t first;
    std::vector<std::size_t> cuts;
  };
  std::vector<Layer> layers(count);
  // Only keep reachable states. Greedy packing from both ends bounds
  // every cut. Cap the backtracking table for adversarial line counts.
  std::size_t start = n, low = n, high = n;
  for (auto remaining = count; remaining > 0; --remaining) {
    const auto k = remaining - 1;
    const auto end = start;
    while (start && (start == end || prefix[end] - prefix[start - 1] <= limit)) --start;
    const auto first = std::max(k, start);
    const auto packed = !k ? 0 : k <= lines.size() ? lines[k - 1].end : n;
    const auto last = std::min(packed, n - (count - k));
    if (first > last || last - first >= budget) return false;
    const auto width = last - first + 1;
    budget -= width;
    auto& layer = layers[k];
    layer.first = first;
    layer.cuts.resize(width);
    const Search search{prefix, limit, tail, cost, first, layer.cuts};
    if (!search.solve(first, last + 1, low, high)) return false;
    tail.swap(cost);
    low = first;
    high = last;
  }
  lines.clear();
  lines.reserve(count);
  std::size_t first = 0;
  for (const auto& layer : layers) {
    const auto end = layer.cuts[first - layer.first];
    lines.push_back({first, end});
    first = end;
  }
  return true;
}

} // namespace

void balance_lines(std::span<const double> sizes, double gap, double capacity,
                   std::size_t count, std::vector<Line>& lines) {
  if (count == sizes.size()) {
    split(lines, count);
    return;
  }
  if (!std::ranges::all_of(sizes, [&](double s) { return s == sizes.front(); })) {
    if (!optimize(sizes, gap, capacity, count, lines)) split(lines, count);
    return;
  }
  // Equal sizes need no search. A line of zero-width items with zero
  // gap has the same cost for all partitions: maximize its first run.
  lines.clear();
  lines.reserve(count);
  std::size_t first = 0;
  for (std::size_t k = count; k != 0; --k) {
    const auto left = sizes.size() - first;
    const auto n = sizes.front() + gap == 0 ? left - k + 1 : (left + k - 1) / k;
    lines.push_back({first, first + n});
    first += n;
  }
}

} // namespace cgpui::flex_detail
