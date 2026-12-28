#pragma once

#include "cgpui/pdf/reader_status.hpp"
#include "reader_selection_range_internal.hpp"

#include <memory>

namespace cgpui::pdf::detail {

// A single pointer drag or keyboard selection owns a cache accessed only
// by its serial background batches. No provider work runs on key delivery.
struct SelectionCache;
enum class SelectionMove { left, right, first, last, page_up, page_down, page };
struct SelectionStep {
  SelectionMove move;
  bool extend;
};

struct TextSelection {
  bool captured = false, dragging = false, queued = false, running = false;
  bool reveal = false, preedit = false;
  PageTarget anchor{}, head{};
  std::optional<BoxRange> keys;
  std::vector<SelectionStep> pending;
  std::shared_ptr<SelectionCache> cache;
  std::stop_source stop;
  SelectionResult result;

  void clear(SelectionStatus& status);
  void queue(SelectionStatus& status);
  void extend(SelectionStatus& status, PageTarget next, bool start);
  void finish();
  bool keyboard_active() const;
  void step(ReaderStatus& view, SelectionStep command);
};

} // namespace cgpui::pdf::detail
