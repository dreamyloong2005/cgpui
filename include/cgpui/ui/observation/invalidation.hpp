#pragma once

#include "cgpui/ui/observation/dispatch.hpp"
#include "cgpui/ui/runtime_ids.hpp"

#include <cstddef>
#include <cstdint>

namespace cgpui {

enum class AsyncOrigin { deferred, timer, task, io, entity, animation };

// One explicit UI-thread request, before coalescing. This does not imply a draw.
struct AsyncInvalidation {
  static constexpr std::size_t max_entries = 128;
  WindowRuntimeId window; // Live target, not necessarily the callback's window.
  AsyncOrigin origin;
  std::uint64_t source_id; // Runtime id, or zero for deferred and entity operations.
  std::uint64_t invocation; // Session-local callback occurrence, shared by its requests.
  DispatchInvalidation invalidation;
  std::uint64_t revision; // Resource revision at the request.
  std::uint64_t dropped; // Evicted requests since the last take, across all windows.
  std::uint64_t order = 0; // Shared with MissedAttempt in this session.
};

} // namespace cgpui
