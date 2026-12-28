#include "runtime_child_redraws_internal.hpp"

#include <algorithm>

namespace cgpui::detail {

ChildRedraws::Frame::Frame(ChildRedraws& queue, WindowRuntimeId id) : queue_(queue) {
  ++queue_.depth_;
  // A native expose can consume the request before its scheduled turn.
  std::erase(queue_.next_, id);
  std::ranges::replace(queue_.batch_, id, WindowRuntimeId{});
}

ChildRedraws::Frame::~Frame() { --queue_.depth_; }

bool ChildRedraws::in_frame() const { return depth_ != 0; }
bool ChildRedraws::ready() const { return !in_frame() && batch_.empty() && !next_.empty(); }

bool ChildRedraws::pending(WindowRuntimeId id) const {
  return std::ranges::contains(next_, id) || std::ranges::contains(batch_, id);
}

bool ChildRedraws::enqueue(WindowRuntimeId id) {
  if (pending(id)) return false;
  next_.push_back(id);
  return next_.size() == 1;
}

std::span<const WindowRuntimeId> ChildRedraws::begin_batch() {
  batch_.swap(next_);
  return batch_;
}

void ChildRedraws::end_batch() { batch_.clear(); }
void ChildRedraws::clear() { next_.clear(); }

} // namespace cgpui::detail
