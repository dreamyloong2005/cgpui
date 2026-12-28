#pragma once

#include "../element_flex_observer_internal.hpp"
#include "cgpui/ui/observation/flex.hpp"

#include <unordered_map>

namespace cgpui {
struct FrameSample;
struct ObservationLimits;

namespace detail {

// One layout transaction. Nested containers can emit between a parent's
// line and its items, so there is no global "current line" cursor.
class FlexTrace final : public flex_detail::LayoutObserver {
 public:
  explicit FlexTrace(const ObservationLimits& limits);
  bool begin(const Element&, Rect, bool horizontal, bool main_reversed, bool cross_reversed,
             float gap, float line_gap, std::size_t lines, std::size_t items) override;
  void line(const Element&, Rect, float free_space, float auto_margin, float spacing) override;
  void item(const Element&, Rect, int order, float before, float after, bool auto_before, bool auto_after) override;
  void bind(const Element&, FrameSample&, std::size_t node);
  void discard(const Element*);

 private:
  struct Entry {
    FlexSample sample;
    std::size_t lines, items;
    std::size_t recorded = 0;
  };
  std::unordered_map<const Element*, Entry> pending_;
  std::size_t max_nodes_, lines_left_, items_left_;
};

} // namespace detail
} // namespace cgpui
