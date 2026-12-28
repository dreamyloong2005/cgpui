#include "cgpui/testing/locator.hpp"

namespace cgpui::testing {

std::optional<NodeHandle> Selection::unique() const {
  if (match != Match::unique || candidates.size() != 1) return {};
  return candidates.front();
}

Selection locate(const FrameSample& frame, const Locator& locator) {
  Selection selection;
  if (locator.key_path.empty() && !locator.role && !locator.name) return selection;
  for (std::size_t i = 0; i < frame.nodes.size(); ++i) {
    const auto& node = frame.nodes[i];
    if (locator.role && node.role != *locator.role) continue;
    if (locator.name && node.name != *locator.name) continue;
    if (!locator.key_path.empty() && (node.key != locator.key_path.back() ||
        node.key.empty() || frame.key_path(i) != locator.key_path)) continue;
    selection.candidates.push_back({frame.key, i});
  }
  if (!selection.candidates.empty()) {
    selection.match = selection.candidates.size() == 1 ? Match::unique : Match::ambiguous;
  }
  return selection;
}

} // namespace cgpui::testing
