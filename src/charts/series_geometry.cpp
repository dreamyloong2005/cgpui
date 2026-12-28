#include "series_internal.hpp"

#include <algorithm>
#include <cmath>

namespace cgpui::charts {
namespace {

std::size_t column(double x, double left, double right, std::size_t pixels) {
  if (left == right) return 0;
  const auto width = right - left;
  const auto ratio = std::isfinite(width) ? (x - left) / width
      : (x / 2 - left / 2) / (right / 2 - left / 2);
  const auto scaled = ratio * static_cast<double>(pixels);
  if (scaled >= static_cast<double>(pixels)) return pixels - 1;
  return static_cast<std::size_t>(scaled);
}

struct Writer {
  struct Bucket {
    std::size_t column, first, last, low, high;
  };
  std::span<const Sample> points;
  std::vector<Vertex>& vertices;
  bool start = true;
  std::optional<Bucket> bucket;

  void emit(std::size_t i) {
    vertices.push_back({i, points[i], start});
    start = false;
  }

  void flush() {
    if (!bucket) return;
    const auto& b = *bucket;
    const auto [early, late] = std::minmax(b.low, b.high);
    emit(b.first);
    if (early != b.first && early != b.last) emit(early);
    if (late != early && late != b.last) emit(late);
    if (b.last != b.first) emit(b.last);
    bucket.reset();
  }

  void gap() {
    flush();
    start = true;
  }

  void add(Bucket next) {
    if (bucket && bucket->column != next.column) flush();
    if (!bucket) {
      bucket = next;
      return;
    }
    bucket->last = next.last;
    if (points[next.low].y < points[bucket->low].y) bucket->low = next.low;
    if (points[next.high].y > points[bucket->high].y) bucket->high = next.high;
  }
};

} // namespace

SeriesGeometry Series::geometry(
    double left, double right, std::size_t pixels, Sampling mode) const {
  SeriesGeometry result;
  if (!size() || !pixels || !std::isfinite(left) || !std::isfinite(right) || left > right)
    return result;
  const auto& points = state_->points;
  const auto begin = std::ranges::lower_bound(points, left, {}, &Sample::x);
  const auto end = std::ranges::upper_bound(begin, points.end(), right, {}, &Sample::x);
  const auto first = static_cast<std::size_t>(begin - points.begin());
  const auto stop = static_cast<std::size_t>(end - points.begin());
  result.visible = stop - first;
  if (first == points.size() || !stop) return result;
  const auto finite = [&](std::size_t i) { return std::isfinite(points[i].y); };
  const auto pixel = [&](std::size_t i) { return column(points[i].x, left, right, pixels); };

  Writer out{points, result.vertices, true, {}};
  if (!result.visible) {
    // A line can traverse the entire viewport between two original samples.
    result.inspected = 2;
    if (finite(first - 1) && finite(first)) {
      out.emit(first - 1);
      out.emit(first);
    }
    return result;
  }
  if (first) {
    ++result.inspected;
    if (finite(first - 1) && finite(first)) out.emit(first - 1);
  }

  for (auto i = first; i < stop;) {
    ++result.inspected;
    if (mode == Sampling::full) {
      if (finite(i)) out.emit(i);
      else out.gap();
      ++i;
      continue;
    }
    const auto col = pixel(i);
    std::size_t consumed = 1;
    for (const auto& [width, blocks] : state_->levels) {
      if (stop - i < width || i % width) continue;
      const auto& block = blocks[i / width];
      const auto last = i + width - 1;
      if (!block.finite) {
        out.gap();
      } else if (block.finite == width && pixel(last) == col) {
        out.add({col, i, last, block.low, block.high});
      } else {
        // Split on both missing samples and changes of pixel column.
        continue;
      }
      consumed = width;
      break;
    }
    if (consumed == 1) {
      if (finite(i)) out.add({col, i, i, i, i});
      else out.gap();
    }
    i += consumed;
  }
  out.flush();
  if (stop < points.size()) {
    ++result.inspected;
    if (finite(stop) && finite(stop - 1)) out.emit(stop);
  }
  return result;
}

} // namespace cgpui::charts
