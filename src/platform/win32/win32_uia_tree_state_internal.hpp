#pragma once

#include "win32_uia_navigation_internal.hpp"

#include <mutex>
#include <unordered_map>

namespace cgpui {

class Win32UiaProviderTree {
 public:
  Win32UiaProviderTree(
      HWND initial_hwnd,
      std::uint64_t initial_root_element_id,
      std::vector<Win32UiaProviderNode> initial_nodes,
      std::function<void(AccessibilityActionRequested)> initial_callback);

  std::mutex mutex;
  HWND hwnd = nullptr;
  std::uint64_t root_element_id = 0;
  std::vector<Win32UiaProviderNode> nodes;
  std::unordered_map<std::uint64_t, std::size_t> node_indices;
  std::unordered_map<std::uint64_t, std::vector<std::uint64_t>> children;
  std::unordered_map<std::uint64_t, IRawElementProviderFragment*> providers;
  std::function<void(AccessibilityActionRequested)> action_callback;
};

} // namespace cgpui
