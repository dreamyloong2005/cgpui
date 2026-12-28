#include "../../src/ui/ui_accessibility_internal.hpp"

#include <cstddef>
#include <cstdint>
#include <cstdlib>
#include <initializer_list>
#include <new>
#include <string>

// Count ordinary C++ allocations only on this test's calling thread. Debug
// library instrumentation is not part of the release allocation contract.
#if defined(NDEBUG) && !defined(_GLIBCXX_DEBUG) && !defined(_LIBCPP_DEBUG) && \
    (!defined(_ITERATOR_DEBUG_LEVEL) || _ITERATOR_DEBUG_LEVEL == 0)
#define CGPUI_TEST_COUNT_NEW
namespace {
thread_local std::size_t* requests = nullptr;
}
void* operator new(std::size_t bytes) {
  auto* p = std::malloc(bytes ? bytes : 1);
  if (!p) throw std::bad_alloc{};
  if (requests) ++*requests;
  return p;
}
void* operator new[](std::size_t bytes) { return ::operator new(bytes); }
void operator delete(void* p) noexcept { std::free(p); }
void operator delete[](void* p) noexcept { std::free(p); }
void operator delete(void* p, std::size_t) noexcept { std::free(p); }
void operator delete[](void* p, std::size_t) noexcept { std::free(p); }
#endif

namespace {
using Tree = cgpui::PlatformAccessibilityTreeUpdate;
using Node = cgpui::PlatformAccessibilityNodeUpdate;
using Event = cgpui::PlatformAccessibilityLiveUpdate;
using Kind = cgpui::PlatformAccessibilityLiveUpdateKind;
using cgpui::append_platform_accessibility_live_updates;

Tree tree(std::initializer_list<Node> nodes) {
  Tree result;
  result.nodes = nodes;
  result.node_count = result.nodes.size();
  return result;
}

bool matches(const Tree& update, std::initializer_list<Event> expected) {
  if (update.live_updates.size() != expected.size()) return false;
  std::size_t index = 0;
  for (const auto& e : expected) {
    const auto& actual = update.live_updates[index++];
    if (actual.kind != e.kind || actual.element_id != e.element_id ||
        actual.value != e.value || actual.text != e.text || actual.focused != e.focused)
      return false;
  }
  return true;
}

bool unchanged() {
  Tree previous;
  for (std::uint64_t id = 1; id <= 1001; ++id)
    previous.nodes.push_back({.element_id = id, .text = std::string(64, 'a'), .value = "ready"});
  previous.node_count = previous.nodes.size();
  Tree renamed = previous;
  renamed.nodes[500].name = "renamed"; // Not a live value/text/focus change.
  renamed.nodes[500].enabled = false;
  append_platform_accessibility_live_updates(renamed, previous);
  if (!renamed.live_updates.empty()) return false;
  Tree update = previous; // Fresh output: a speculative reserve must also be visible.
#ifdef CGPUI_TEST_COUNT_NEW
  std::size_t calls = 0;
  requests = &calls;
#endif
  append_platform_accessibility_live_updates(update, previous);
#ifdef CGPUI_TEST_COUNT_NEW
  requests = nullptr;
  if (calls != 0) return false;
#endif
  return update.live_updates.empty();
}

bool ordered_changes() {
  const auto previous = tree({{.element_id = 2, .text = "removed"},
                              {.element_id = 4, .text = "old", .value = "one"},
                              {.element_id = 6, .value = "removed"},
                              {.element_id = 8, .value = "keep", .focused = true}});
  auto update = tree({{.element_id = 1, .value = "inserted"},
                      {.element_id = 4, .text = "new", .value = "two", .focused = true},
                      {.element_id = 5, .text = "inserted"},
                      {.element_id = 8, .value = "keep"}, {.element_id = 9, .text = "tail"}});
  const Event existing{Kind::text_changed, 17, "prior", "event", true};
  update.live_updates.push_back(existing);
  append_platform_accessibility_live_updates(update, previous);
  return matches(update, {existing, {Kind::value_changed, 4, "two", "new", true},
                          {Kind::text_changed, 4, "two", "new", true},
                          {Kind::focus_changed, 4, "two", "new", true},
                          {Kind::focus_changed, 8, "keep", "", false}});
}

bool reordered() {
  const auto ordered = tree({{.element_id = 3, .value = "a"}, {.element_id = 7, .text = "b"}});
  auto reversed = tree({{.element_id = 7, .text = "B"}, {.element_id = 3, .value = "A"}});
  append_platform_accessibility_live_updates(reversed, ordered);
  if (!matches(reversed, {{Kind::text_changed, 7, "", "B"}, {Kind::value_changed, 3, "A", ""}}))
    return false;
  auto restore = ordered;
  append_platform_accessibility_live_updates(restore, reversed);
  return matches(restore, {{Kind::value_changed, 3, "a", ""}, {Kind::text_changed, 7, "", "b"}});
}

bool duplicates(bool ordered) {
  const Node first{.element_id = 2, .text = "first"};
  const Node second{.element_id = 2, .text = "second"};
  const Node other{.element_id = 5, .text = "end"};
  const auto previous = ordered ? tree({first, second, other}) : tree({first, other, second});
  auto update = tree({first, second, first, {.element_id = 5, .text = "changed"}});
  append_platform_accessibility_live_updates(update, previous);
  return matches(update, {{Kind::text_changed, 2, "", "second"},
                          {Kind::text_changed, 5, "", "changed"}});
}
} // namespace

int main() {
  Tree empty;
  auto added = tree({{.element_id = 1, .value = "new", .focused = true}});
  append_platform_accessibility_live_updates(added, empty);
  append_platform_accessibility_live_updates(empty, added);
  if (!added.live_updates.empty() || !empty.live_updates.empty()) return 1;
  if (!unchanged()) return 2;
  if (!ordered_changes()) return 3;
  if (!reordered()) return 4;
  if (!duplicates(true) || !duplicates(false)) return 5;
}
