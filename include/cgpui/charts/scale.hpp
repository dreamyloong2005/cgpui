#pragma once

#include <cstddef>
#include <string>
#include <vector>

namespace cgpui::charts {

struct Range {
  double low = 0;
  double high = 1;
  bool operator==(const Range&) const = default;
};

// A finite increasing axis. Reversed endpoints swap, constants get
// padding, and non-finite domains fall back to [0, 1].
class Scale {
 public:
  explicit Scale(Range domain = {});
  [[nodiscard]] Range domain() const;
  // Linear extrapolation is intentional for geometry crossing the viewport.
  // Invalid inputs map to the low end; overflow saturates at finite limits.
  [[nodiscard]] double unit(double value) const;
  [[nodiscard]] double value(double unit) const;
  // Approximate label count. Zero suppresses ticks; density is bounded.
  [[nodiscard]] std::vector<double> ticks(std::size_t target) const;

 private:
  Range domain_;
};

[[nodiscard]] std::string tick_label(double value, double step);

// All operations are in data coordinates. A full view follows the domain;
// a zoomed view at its right edge follows appended data at the same width.
class Viewport {
 public:
  [[nodiscard]] Range domain() const;
  [[nodiscard]] Range visible() const;
  void set_domain(Range domain, bool reset = false);
  // Reject reversed, empty or invalid requests. Fit against either edge
  // before shrinking the requested width. Return true only on change.
  bool show(Range visible);
  // factor > 1 zooms in. The anchor is a fraction of the current view.
  bool zoom(double factor, double anchor = 0.5);
  // Positive fractions move right by a multiple of the visible width.
  bool pan(double fraction);
  bool reset();

 private:
  Range domain_;
  Range visible_;
  bool initialized_ = false;
};

} // namespace cgpui::charts
