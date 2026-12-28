#pragma once

#include "cgpui/ui/runtime_ids.hpp"

#include <chrono>
#include <cstddef>
#include <cstdint>
#include <optional>
#include <vector>

namespace cgpui {
class FrameObserver;
enum class AccessibilityRole;
}

namespace cgpui::devtools {

enum class InspectionScope { statistics, tree_and_statistics };
enum class InspectionStatus { disabled, idle, pending, active, denied, revoked, disconnected, expired, invalidated };

struct InspectionRequest {
  WindowRuntimeId window;
  InspectionScope scope = InspectionScope::statistics;
  std::chrono::milliseconds duration{};
  friend bool operator==(const InspectionRequest&, const InspectionRequest&) = default;
};

// Frame-local indices, never runtime handles, text or values.
struct InspectionNode {
  std::optional<std::size_t> parent;
  AccessibilityRole role{};
};

struct InspectionSnapshot {
  std::uint64_t frame = 0;
  std::size_t paint_commands = 0, submitted_commands = 0;
  std::vector<InspectionNode> nodes;
};

// UI-thread, one local connection. The app owns approval, revocation and the
// observer. Pass only the returned projection to the read-only viewer.
class InspectionSession {
 public:
  explicit InspectionSession(bool enabled = false);
  InspectionSession(const InspectionSession&) = delete;
  InspectionSession& operator=(const InspectionSession&) = delete;
  [[nodiscard]] bool request(const FrameObserver&, InspectionRequest);
  [[nodiscard]] bool approve(const FrameObserver&, InspectionRequest confirmed);
  [[nodiscard]] InspectionStatus status();
  [[nodiscard]] std::optional<InspectionSnapshot> read(const FrameObserver&);
  void deny();
  void revoke();
  void disconnect();

 private:
  InspectionStatus status_;
  InspectionRequest request_;
  std::uint64_t session_ = 0, generation_ = 0;
  std::chrono::steady_clock::time_point expires_;
};

} // namespace cgpui::devtools
