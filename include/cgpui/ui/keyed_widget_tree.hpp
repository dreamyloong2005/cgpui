#pragma once

#include "cgpui/ui/runtime_ids.hpp"
#include "cgpui/ui/widget_tree.hpp"

#include <span>
#include <string_view>

namespace cgpui {
class WindowRuntime;

// A small, window-wide tree in parent-first order. Parent 0 is the viewport;
// other indices are one-based. Keys must be unique across all parents.
struct KeyedWidget {
  std::string_view key;
  std::size_t parent = 0;
  WidgetNode node;
  ElementId* id_out = nullptr;
};

// Keep one owner for the lifetime of a window. Matching key + role preserves
// the routing id and ElementTree state across reordering and reparenting.
// The owner must be the only installer of the window's tree.
class KeyedWidgetTree {
 public:
  KeyedWidgetTree() = default;
  KeyedWidgetTree(const KeyedWidgetTree&) = delete;
  KeyedWidgetTree& operator=(const KeyedWidgetTree&) = delete;

  // Consumes the nodes on success. Invalid declarations leave the tree,
  // output ids, and window input untouched.
  [[nodiscard]] bool install(const WindowRuntimeContext& context, std::span<KeyedWidget> nodes);
  // A committed removal counts even when another edit restores the key
  // before the next render. The old id is retired on the next install.
  void forget(std::string_view key);
  // After committing a batch, disarm removed leaves even if the window
  // cannot draw. Surviving children of a replaced container stay active.
  void retire_forgotten_leaves(const WindowRuntimeContext& context);

 private:
  [[nodiscard]] bool forgotten(const Element& element) const;
  void publish(const WindowRuntimeContext& context, std::unique_ptr<ElementTree> tree,
               ElementTree* previous);

  WindowRuntime* runtime_ = nullptr;
  WindowRuntimeId window_;
  const ElementTree* installed_ = nullptr;
  std::vector<std::string> forgotten_;
};
} // namespace cgpui
