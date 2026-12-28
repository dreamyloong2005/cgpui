#include "win32_uia_tree_state_internal.hpp"
#include "win32_uia_lifetime_internal.hpp"

#include <UIAutomationCoreApi.h>

#include <cstdlib>
#include <iostream>
#include <new>
#include <utility>

namespace {
// Only ordinary C++ requests made by this thread during replacement. The
// caller's node and callback copies are deliberately outside the interval.
struct Requests {
  std::size_t calls = 0, bytes = 0;
  std::size_t fail_at = 0;
};
thread_local Requests* active = nullptr;
struct Count {
  explicit Count(Requests& requests) { active = &requests; }
  ~Count() { active = nullptr; }
};
} // namespace

void* operator new(std::size_t bytes) {
  if (active) {
    active->bytes += bytes;
    if (++active->calls == active->fail_at) throw std::bad_alloc{};
  }
  if (auto* ptr = std::malloc(bytes ? bytes : 1)) return ptr;
  throw std::bad_alloc{};
}
void* operator new[](std::size_t bytes) { return ::operator new(bytes); }
void operator delete(void* ptr) noexcept { std::free(ptr); }
void operator delete[](void* ptr) noexcept { std::free(ptr); }
void operator delete(void* ptr, std::size_t) noexcept { std::free(ptr); }
void operator delete[](void* ptr, std::size_t) noexcept { std::free(ptr); }

namespace {
using namespace cgpui;
using Nodes = std::vector<Win32UiaProviderNode>;

void replace(const Win32UiaProviderTreeHandle& tree, Nodes nodes, Requests& requests,
             std::function<void(AccessibilityActionRequested)> callback = {}) {
  Count scope(requests);
  replace_win32_uia_provider_tree_state(
      tree, HWND_MESSAGE, 1, std::move(nodes), std::move(callback));
}

bool matches_fresh(const Win32UiaProviderTreeHandle& tree, const Nodes& nodes) {
  const auto fresh = create_win32_uia_provider_tree(nullptr, 1, nodes, {});
  return tree->node_indices == fresh->node_indices &&
         tree->children == fresh->children && tree->nodes.size() == nodes.size();
}

Requests repeat_providers(const Nodes& nodes) {
  Win32UiaProviderTreeHandle tree;
  std::vector<IRawElementProviderSimple*> providers;
  reconcile_win32_uia_provider_lifetime(tree, nullptr, 1, {}, nodes, {}, providers);
  Requests requests;
  {
    Count scope(requests);
    reconcile_win32_uia_provider_lifetime(tree, nullptr, 1, nodes, nodes, {}, providers);
  }
  retire_win32_uia_provider_lifetime(tree, providers);
  return requests;
}
} // namespace

int main() {
  using namespace cgpui;
  Nodes nodes{{.element_id = 1, .child_count = 1000}};
  for (std::uint64_t id = 2; id <= 1001; ++id)
    nodes.push_back({.element_id = id, .parent_element_id = 1});
  auto tree = create_win32_uia_provider_tree(nullptr, 0, nodes, {});
  nodes[1].focused = true;
  nodes[1].text = "changed";
  nodes[1].bounds = Rect{{10, 20}, {30, 40}};
  nodes.back().enabled = false;
  std::uint64_t invoked = 0;
  Requests stable;
  replace(tree, nodes, stable, [&](AccessibilityActionRequested a) { invoked = a.element_id; });
  if (!matches_fresh(tree, nodes) || tree->hwnd != HWND_MESSAGE || tree->root_element_id != 1 ||
      !tree->nodes[1].focused || tree->nodes[1].text != "changed" ||
      !tree->nodes[1].bounds || tree->nodes[1].bounds->size.width != 30 ||
      request_win32_uia_action(tree, {.element_id = 2}) != S_OK || invoked != 2 ||
      request_win32_uia_action(tree, {.element_id = 1001}) != UIA_E_ELEMENTNOTENABLED)
    return 1;

  // A failed reparent or reorder must preserve both old indexes and the payload.
  auto changed = nodes;
  changed.back().parent_element_id = 2;
  changed[0].child_count = 999;
  changed[1].child_count = 1;
  changed[1].text = "replacement";
  auto reordered = changed;
  std::swap(reordered[2], reordered[3]);
  for (const bool full : {false, true}) {
    Requests fault{.fail_at = full ? 32U : stable.calls + 1};
    try {
      replace(tree, full ? reordered : changed, fault);
      return 2;
    } catch (const std::bad_alloc&) {
      invoked = 0;
      if (fault.calls != fault.fail_at || !matches_fresh(tree, nodes) ||
          tree->nodes.back().parent_element_id != 1 || tree->nodes[1].text != "changed" ||
          request_win32_uia_action(tree, {.element_id = 3}) != S_OK || invoked != 3) return 3;
    }
  }
  Requests links, rebuilt;
  replace(tree, changed, links);
  if (!matches_fresh(tree, changed) || tree->nodes.back().parent_element_id != 2 ||
      tree->nodes[1].text != "replacement" ||
      request_win32_uia_action(tree, {.element_id = 3}) != UIA_E_NOTSUPPORTED)
    return 4;
  changed.swap(reordered);
  replace(tree, changed, rebuilt);
  if (!matches_fresh(tree, changed) || tree->children.at(1)[1] != 4) return 6;
  std::cout << "UIA_INDEX nodes=" << nodes.size() << " stable_calls=" << stable.calls << " stable_bytes=" << stable.bytes
            << " reparent_calls=" << links.calls << " reparent_bytes=" << links.bytes
            << " rebuild_calls=" << rebuilt.calls << " rebuild_bytes=" << rebuilt.bytes << '\n';
  // Account for debug STL iterator proxies when moving the input vector.
  if (stable.calls > 2 || stable.bytes >= links.bytes || links.bytes >= rebuilt.bytes ||
      links.calls >= rebuilt.calls || rebuilt.calls < 32) return 5;
  changed.pop_back();
  changed[1].child_count = 0;
  replace_win32_uia_provider_tree_state(tree, nullptr, 1, changed, {});
  if (!matches_fresh(tree, changed) ||
      request_win32_uia_action(tree, {.element_id = 1001}) != UIA_E_ELEMENTNOTAVAILABLE)
    return 7;
  changed.push_back({.element_id = 4000, .parent_element_id = 1});
  ++changed.front().child_count;
  replace_win32_uia_provider_tree_state(tree, nullptr, 1, changed, {});
  if (!matches_fresh(tree, changed) || tree->node_indices.at(4000) != 1000) return 8;
  invalidate_win32_uia_provider_tree(tree);
  if (!tree->nodes.empty() || !tree->children.empty() || !tree->node_indices.empty() ||
      request_win32_uia_action(tree, {.element_id = 2}) != UIA_E_ELEMENTNOTAVAILABLE)
    return 9;
  replace_win32_uia_provider_tree_state(tree, nullptr, 1, nodes, {});
  if (!matches_fresh(tree, nodes)) return 10;

  // Both runs have stable topology and payload. Only one can prove unique IDs in order.
  const auto ascending = repeat_providers(nodes);
  std::swap(nodes[2], nodes[3]);
  const auto unsorted = repeat_providers(nodes);
  std::cout << "UIA_PROVIDER nodes=" << nodes.size() << " ordered_calls=" << ascending.calls
            << " ordered_bytes=" << ascending.bytes << " unsorted_calls=" << unsorted.calls
            << " unsorted_bytes=" << unsorted.bytes << '\n';
  return ascending.calls < unsorted.calls && ascending.bytes < unsorted.bytes ? 0 : 11;
}
