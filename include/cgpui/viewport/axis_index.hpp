#pragma once

#include <cstddef>
#include <unordered_map>

namespace cgpui {

struct AxisRange {
  std::size_t first = 0;
  std::size_t end = 0; // exclusive
};

struct AxisAnchor {
  std::size_t index = 0;
  double inset = 0;
};

// Logical pixels. Uniform axes allocate nothing. A sparse Fenwick tree
// stores deviations from the default, not one entry per logical item.
class AxisIndex {
 public:
  explicit AxisIndex(std::size_t count, double default_extent);
  [[nodiscard]] std::size_t count() const;
  [[nodiscard]] std::size_t overrides() const;
  [[nodiscard]] double extent(std::size_t index) const;
  bool resize(std::size_t index, double extent);
  [[nodiscard]] double offset(std::size_t boundary) const;
  [[nodiscard]] double total() const;
  // Returns count() past the end. Negative offsets clamp to zero.
  [[nodiscard]] std::size_t index_at(double position) const;
  [[nodiscard]] AxisRange visible(double start, double length, std::size_t overscan = 0) const;
  [[nodiscard]] AxisAnchor anchor(double position) const;
  // Callers may remap index by stable key before restoring after a reorder.
  [[nodiscard]] double restore(AxisAnchor anchor, double viewport) const;

 private:
  struct Delta { double sum = 0; std::size_t entries = 0; };
  std::size_t count_;
  double default_;
  std::unordered_map<std::size_t, double> sizes_;
  std::unordered_map<std::size_t, Delta> tree_;
};

} // namespace cgpui
