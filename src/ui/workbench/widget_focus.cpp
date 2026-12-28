#include "cgpui/ui/widget_tree.hpp"

#include <utility>

namespace cgpui {

void WidgetTreeBuilder::preserve_focus(const std::function<void()>& append) {
  if (!focused_element_ || !focused_element_->value) return append();

  const auto begin = pending_.size();
  // A widget may explicitly request another node or clear a host request.
  // Distinguish either operation from leaving the pending request alone.
  const ElementId unchanged{};
  const auto fallback = std::exchange(focus_request_, &unchanged);
  try {
    append();
  } catch (...) {
    focus_request_ = fallback;
    throw;
  }
  if (focus_request_ != &unchanged) return;
  focus_request_ = fallback;

  // Before finish(), each retained output still contains the previous ID.
  // Keep its address, not the number: the new tree can reuse that number
  // for an entirely different widget. Never guess between stale matches.
  const ElementId* match = nullptr;
  for (auto i = begin; i < pending_.size(); ++i) {
    const auto& entry = pending_[i];
    if (!entry.id_out || *entry.id_out != *focused_element_) continue;
    if (match || !entry.stable || !entry.node.enabled || !entry.node.focusable) return;
    match = entry.id_out;
  }
  if (match) request_focus(match);
}

} // namespace cgpui
