#pragma once

#include "cgpui/ui/observation/attempt.hpp"
#include "cgpui/ui/observation/capture.hpp"
#include "cgpui/ui/observation/invalidation.hpp"

#include <memory>
#include <string_view>

namespace cgpui {

class TestApp;
class PaintList;
class TestAppWindow;
class WindowRuntime;
struct WindowRuntimeContext;
struct ObservationLimits {
  std::size_t max_nodes = 16384;
  std::size_t max_depth = 256;
  std::size_t max_string_bytes = 4 * 1024 * 1024;
  std::size_t max_capture_bytes = 64 * 1024 * 1024;
  std::size_t max_paint_commands = 0; // Opt-in. Only explicit marks are copied.
  std::size_t max_grid_tracks = 0; // Opt-in per frame; incomplete grids are omitted.
  std::size_t max_flex_items = 0; // Opt-in CSS Flex; omit whole containers on overflow.
};
enum class ObservationStatus { unavailable, pending, ready, failed, limit_exceeded };

// One UI-thread session per runtime. Share immutable results among readers.
// Destruction detaches without touching application frame/render callbacks.
class FrameObserver {
 public:
  explicit FrameObserver(WindowRuntime& runtime, ObservationLimits limits = {});
  explicit FrameObserver(const TestApp& app, ObservationLimits limits = {});
  ~FrameObserver();
  FrameObserver(const FrameObserver&) = delete;
  FrameObserver& operator=(const FrameObserver&) = delete;

  // Optional frame-local identity for static and widget nodes. Call during
  // render, once routing ids are known. Does not mutate the installed tree.
  static void tag(const WindowRuntimeContext& context, ElementId element, std::string_view key);
  // Mark [first, commands().size()) immediately after painting this owner.
  // Ranges must be disjoint and in command order.
  static void mark_paint(PaintList& list, ElementId owner, std::size_t first,
                         PaintOrigin origin = PaintOrigin::unknown);

  // Request the next draw for one live window. Keep the ticket until completion.
  [[nodiscard]] CaptureTicket request_capture(WindowRuntime& runtime, WindowRuntimeId window);
  [[nodiscard]] CaptureTicket request_capture(const TestAppWindow& window);
  // Suppress collection and cancel pending work for a tool window in this session.
  void exclude_window(WindowRuntimeId window);
  // Stamp subsequent draws in this session. Does not itself request a frame.
  void set_resource_revision(std::uint64_t revision);

  // Default off (0). Changing the limit, clamped to MissedAttempt::max_entries,
  // discards queued records and stops tracking in-flight draws.
  void set_attempt_limit(std::size_t entries);
  // Oldest first. Completed records remain readable even after run() returns.
  [[nodiscard]] std::optional<MissedAttempt> take_missed_attempt();
  // Independent queue, same opt-in and reset rules. Includes coalesced requests.
  void set_async_limit(std::size_t entries);
  [[nodiscard]] std::optional<AsyncInvalidation> take_async_invalidation();
  // Off by default. Collect only complete draws under one setting.
  void set_ui_timing(bool enabled);

  // Opt in to handler results, per event. Zero (default) disables tracing.
  // Clamped to DispatchTrace::max_steps; changing the limit discards in-flight traces.
  void set_dispatch_limit(std::size_t steps);
  // Pass the exact after-event callback context, not a copy. Returns null
  // outside the callback, for excluded windows or when no steps were recorded.
  [[nodiscard]] std::shared_ptr<const DispatchTrace> dispatch_trace(
      const WindowRuntimeContext& context) const;

  [[nodiscard]] ObservationStatus status(WindowRuntimeId window) const;
  [[nodiscard]] bool observes(const TestAppWindow& window) const;
  [[nodiscard]] std::shared_ptr<const FrameSample> latest(WindowRuntimeId window) const;
  [[nodiscard]] std::shared_ptr<const FrameSample> latest(const TestAppWindow& window) const;
  [[nodiscard]] std::shared_ptr<const NodeSample> resolve(NodeHandle handle) const;
  // Queries the live tree only while this exact frame is current. Does not route input.
  [[nodiscard]] std::optional<ElementId> hit_test(
      WindowRuntime& runtime, FrameKey frame, Point point) const;
  [[nodiscard]] std::optional<ElementId> hit_test(const TestAppWindow& window, Point point) const;
  [[nodiscard]] std::optional<EventDispatchRecord> last_event(const TestAppWindow& window) const;

 private:
  [[nodiscard]] bool observes(const WindowRuntime& runtime) const;
  class State;
  std::shared_ptr<State> state_;
};

} // namespace cgpui
