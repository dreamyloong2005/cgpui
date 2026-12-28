#include "element_grid_lanes_internal.hpp"

#include <algorithm>
#include <cmath>
#include <deque>

namespace cgpui::grid_detail {
namespace {

struct Interval { float start, end; };

struct Candidate {
  int start;
  float position;
};

// The tie threshold is relative to the global minimum, not pairwise
// distances. Scan in track order with a single wrap at the cursor.
Candidate choose(const std::vector<Candidate>& choices, int cursor, float tolerance, bool reverse) {
  const float best = std::ranges::min(choices, {}, &Candidate::position).position;
  const auto first = std::ranges::find_if(choices, [&](Candidate c) {
    return c.position <= best + tolerance;
  });
  const auto next = std::find_if(first, choices.end(), [&](Candidate c) {
    return c.position <= best + tolerance && (reverse ? c.start <= cursor : c.start >= cursor);
  });
  return next == choices.end() ? *first : *next;
}

float first_hole(const std::vector<std::vector<Interval>>& occupied, Range range, float size) {
  float start = 0;
  for (;;) {
    const float original = start;
    for (int i = range.start; i < range.end(); ++i) {
      for (auto [a, b] : occupied[i])
        if (start < b && start + size > a) start = b;
    }
    if (original == start) return start;
  }
}

} // namespace

bool stack_lanes(GridLaneLayout& result, const Axis& axis, std::span<const LaneItem> items,
                 GridLaneOptions options, float gap, const LaneMeasure& measure) {
  const int n = static_cast<int>(axis.sizes.size());
  std::vector<float> running(n);
  std::vector<std::vector<Interval>> occupied(options.dense ? n : 0);
  const bool reverse = options.track_reverse;
  const int initial = reverse ? n : 0;
  int cursor = initial;
  result.areas.resize(items.size());
  // Record the first and last occupants *before* any self-alignment.
  // Iteration is in order-modified document order; dense insertion can
  // precede an existing occupant, but a later tie stays after it.
  std::vector<std::size_t> first(n, items.size()), last(n, items.size());
  std::vector<Candidate> candidates;
  for (const auto& [source, range, index, child] : items) {
    candidates.clear();
    const int span = range.span;
    if (range.definite()) {
      candidates.push_back({range.start, *std::max_element(running.begin() + range.start,
                                                          running.begin() + range.end())});
    } else {
      // A sliding maximum gives all legal starts in one pass, even when
      // the span is thousands of tracks wide. A collapsed track breaks a run.
      std::deque<int> maxima;
      int first = 0;
      for (int i = 0; i < n; ++i) {
        if (axis.sizing[i].collapsed) {
          first = i + 1;
          maxima.clear();
          continue;
        }
        if (!maxima.empty() && maxima.front() <= i - span) maxima.pop_front();
        while (!maxima.empty() && running[maxima.back()] <= running[i]) maxima.pop_back();
        maxima.push_back(i);
        if (i + 1 - first >= span)
          candidates.push_back({i + 1 - span, running[maxima.front()]});
      }
      if (candidates.empty()) return false;
      if (reverse) std::ranges::reverse(candidates);
    }
    // The cursor is a line, not a track. In reverse order the leading
    // edge is the end of the *next* item, whose span may be different.
    auto pick = choose(candidates, reverse ? cursor - span : cursor, options.fit_tolerance, reverse);
    const float breadth = axis.length({pick.start, span});
    // A wrapping child needs the chosen lane width. Dense backfill
    // considers only holes of that same width, so measure exactly once.
    if (measure) measure(index, {pick.start, span}, breadth);
    const float size = positive(source->stacking_size);
    bool backfilled = false;
    if (options.dense) {
      std::vector<Candidate> earlier;
      for (auto c : candidates) {
        Range slot{c.start, span};
        if (axis.length(slot) != breadth) continue;
        const float y = first_hole(occupied, slot, size + gap);
        // A skipped space at the same stacking position is earlier only
        // when its track precedes the normal placement in flow order.
        // Fit tolerance breaks ties between openings, never moves us down.
        const bool precedes = reverse ? c.start > pick.start : c.start < pick.start;
        if (y < c.position && y + size + gap <= c.position &&
            (y < pick.position || (y == pick.position && precedes)))
          earlier.push_back({slot.start, y});
      }
      if (!earlier.empty()) {
        pick = choose(earlier, initial, options.fit_tolerance, reverse);
        backfilled = true;
      }
    }
    if (!backfilled && !range.definite())
      cursor = reverse ? pick.start : pick.start + span;
    const float end = pick.position + size;
    if (!std::isfinite(end + gap)) return false;
    for (int i = pick.start; i < pick.start + span; ++i) {
      if (options.dense) occupied[i].push_back({pick.position, end + gap});
      if (first[i] == items.size() || pick.position < result.areas[first[i]].stacking_offset)
        first[i] = index;
      if (last[i] == items.size() || pick.position >= result.areas[last[i]].stacking_offset)
        last[i] = index;
      running[i] = std::max(running[i], end + gap);
    }
    result.stacking_size = std::max(result.stacking_size, end);
    result.areas[index] = {pick.start, span, static_cast<float>(axis.offsets[pick.start]),
                           breadth, pick.position, !range.definite()};
  }
  for (int i = 0; i < n; ++i) {
    if (first[i] == items.size()) continue;
    result.areas[first[i]].first_in_track = true;
    result.areas[last[i]].last_in_track = true;
  }
  return true;
}

} // namespace cgpui::grid_detail
