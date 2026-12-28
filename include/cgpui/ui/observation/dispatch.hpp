#pragma once

#include "cgpui/ui/runtime_actions.hpp"

#include <cstddef>
#include <cstdint>
#include <optional>
#include <vector>

namespace cgpui {

// These are actual runtime calls, not a reconstruction of the hit-test path.
// Pointer capture redirects the target; there is no separate capture walk.
enum class DispatchStage {
  target, bubble, click_target, click_bubble, view, action, accessibility, scroll, text_selection
};

// Strongest same-window request before scheduling/coalescing, not proof of a frame.
enum class DispatchInvalidation { none, paint, layout, render };

struct DispatchStep {
  DispatchStage stage;
  std::optional<ElementId> element;
  std::optional<ViewId> view;
  std::optional<ActionScope> action;
  EventResult result;
  // Synchronous requests within this call, excluding nested handlers and events.
  DispatchInvalidation invalidation = DispatchInvalidation::none;
  // Wall time around the invocation, including nested work. Do not sum these.
  std::optional<std::uint64_t> elapsed_ns;
};

struct DispatchTrace {
  static constexpr std::size_t max_steps = 256;
  // In return order: a nested action completes before its calling element.
  // An action handler's result need not be the enclosing event's result.
  std::vector<DispatchStep> steps;
  bool truncated = false;
  // Includes requests before a handler and beyond the retained prefix.
  DispatchInvalidation invalidation = DispatchInvalidation::none;
};

} // namespace cgpui
