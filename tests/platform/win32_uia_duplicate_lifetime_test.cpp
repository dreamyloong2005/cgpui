#include "win32_uia_lifetime_internal.hpp"
#include "win32_uia_navigation_internal.hpp"

#include <UIAutomationClient.h>
#include <UIAutomationCoreApi.h>

#include <iostream>
#include <vector>

namespace {
using namespace cgpui;
using Nodes = std::vector<Win32UiaProviderNode>;

bool first_child(const Win32UiaProviderTreeHandle& tree, IRawElementProviderSimple* first) {
  IRawElementProviderFragment* expected = nullptr;
  if (first->QueryInterface(IID_IRawElementProviderFragment, reinterpret_cast<void**>(&expected)) != S_OK)
    return false;
  IRawElementProviderFragment* result = nullptr;
  const auto hr = navigate_win32_uia_fragment(tree, 1, NavigateDirection_FirstChild, &result);
  const bool valid = hr == S_OK && result == expected;
  if (result) result->Release();
  expected->Release();
  return valid;
}

bool unavailable(IRawElementProviderSimple* held) {
  VARIANT value{};
  const auto hr = held->GetPropertyValue(UIA_NamePropertyId, &value);
  VariantClear(&value);
  return hr == UIA_E_ELEMENTNOTAVAILABLE;
}

// Slot ownership is per provider, even when two input nodes have the same ID.
bool exercise(bool truncate) {
  const Nodes before{{.element_id = 1, .child_count = 2},
                     {.element_id = 2, .parent_element_id = 1, .name = "first"},
                     {.element_id = 2, .parent_element_id = 1, .name = "duplicate"}};
  Nodes after{before.front(), before[1]};
  after.front().child_count = 1;
  Win32UiaProviderTreeHandle tree;
  std::vector<IRawElementProviderSimple*> slots;
  const auto initial = reconcile_win32_uia_provider_lifetime(tree, nullptr, 1, {}, before, {}, slots);
  if (initial.created_count != 3 || slots.size() != 3 || !slots[1] || !slots[2] || slots[1] == slots[2])
    return false;
  auto* first = slots[1];
  auto* extra = slots[2];
  extra->AddRef();
  const bool initial_match = first_child(tree, first);
  const auto changed = reconcile_win32_uia_provider_lifetime(
      tree, nullptr, 1, truncate ? after : before, after, {}, slots);
  const bool released = unavailable(extra);
  const bool current = slots.size() == 2 && slots[1] == first && first_child(tree, first);
  const auto remaining = extra->Release();
  retire_win32_uia_provider_lifetime(tree, slots);
  std::cout << "UIA_EXTRA truncated=" << truncate << " first=" << initial_match
            << " retired=" << changed.retired_count << " unavailable=" << released
            << " remaining=" << remaining << " current=" << current << '\n';
  return initial_match && released && current && !remaining && changed.reused_count == 2 &&
         changed.retired_count == 1 && !changed.created_count && changed.active_count == 2;
}

bool recreate_unpaired_id() {
  const Nodes before{{.element_id = 1, .child_count = 1}, {.element_id = 2, .parent_element_id = 1}};
  Win32UiaProviderTreeHandle tree;
  std::vector<IRawElementProviderSimple*> slots;
  reconcile_win32_uia_provider_lifetime(tree, nullptr, 1, {}, before, {}, slots);
  auto* held = slots.at(1);
  if (!held) return false;
  held->AddRef();
  const auto stats = reconcile_win32_uia_provider_lifetime(tree, nullptr, 1, {before.front()}, before, {}, slots);
  const bool fresh = slots[1] && slots[1] != held && first_child(tree, slots[1]);
  const bool retired = unavailable(held);
  const auto remaining = held->Release();
  retire_win32_uia_provider_lifetime(tree, slots);
  std::cout << "UIA_RECREATE retired=" << retired << " remaining=" << remaining << " fresh=" << fresh << '\n';
  return fresh && retired && !remaining && stats.retired_count == 1 &&
         stats.created_count == 1 && stats.reused_count == 1;
}
} // namespace

int main() {
  const bool duplicate = exercise(false);
  const bool surplus = exercise(true);
  const bool fresh = recreate_unpaired_id();
  return duplicate && surplus && fresh ? 0 : 1;
}
