#pragma once

#include "cgpui/ui/runtime_ids.hpp"

#include <span>
#include <vector>

namespace cgpui::detail {

// Only IDs survive a callback. A frame can close or repaint its siblings
// while a native redraw is being dispatched synchronously.
class ChildRedraws {
 public:
  class Frame {
   public:
    Frame(ChildRedraws& queue, WindowRuntimeId id);
    ~Frame();
    Frame(const Frame&) = delete;
    Frame& operator=(const Frame&) = delete;
   private:
    ChildRedraws& queue_;
  };

  bool in_frame() const;
  bool ready() const;
  bool pending(WindowRuntimeId id) const;
  bool enqueue(WindowRuntimeId id);
  std::span<const WindowRuntimeId> begin_batch();
  void end_batch();
  void clear();

 private:
  unsigned depth_ = 0;
  std::vector<WindowRuntimeId> next_, batch_;
};

} // namespace cgpui::detail
