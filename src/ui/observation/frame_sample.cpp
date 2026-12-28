#include "cgpui/ui/observation/frame.hpp"

#include <algorithm>

namespace cgpui {

std::vector<std::string> FrameSample::key_path(std::size_t index) const {
  std::vector<std::string> result;
  if (index >= nodes.size()) return result;
  for (;;) {
    const auto& node = nodes[index];
    if (!node.key.empty()) result.push_back(node.key);
    if (!node.parent || *node.parent >= index) break;
    index = *node.parent;
  }
  std::ranges::reverse(result);
  return result;
}

} // namespace cgpui
