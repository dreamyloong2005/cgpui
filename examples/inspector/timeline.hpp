#pragma once

#include "live_progress.hpp"
#include "timeline_input.hpp"
#include "timeline_presented.hpp"
#include "cgpui/ui/observation/attempt.hpp"
#include "cgpui/ui/observation/dispatch.hpp"
#include "cgpui/ui/observation/invalidation.hpp"

#include <deque>
#include <variant>

namespace inspector {

// Metadata only. Never retain event payloads, nodes, captured pixels or program handles.
struct Dispatch {
  cgpui::EventKind kind;
  std::uint64_t view;
  std::optional<cgpui::ElementId> target;
  std::size_t depth;
  bool consumed, cancelled;
  std::optional<std::size_t> steps;
  bool truncated = false;
  bool history_clipped = false;
  cgpui::DispatchInvalidation invalidation = cgpui::DispatchInvalidation::none;
};

struct HandlerReturn {
  std::uint64_t dispatch_sequence; // timeline row, not the runtime dispatch count
  std::size_t ordinal;
  cgpui::DispatchStep step;
};

struct Reload {
  Commit result;
  std::uint64_t attempted, active;
  std::size_t line, column;
};

struct AttemptRun { cgpui::MissedAttempt first; std::uint64_t last; };
struct Entry {
  std::uint64_t sequence;
  cgpui::WindowRuntimeId window; // zero for a session-wide reload
  std::variant<Dispatch, HandlerReturn, Presented, Reload, InputChange, AttemptRun, cgpui::AsyncInvalidation> detail;
};

class Timeline {
 public:
  static constexpr std::size_t capacity = 128;
  static constexpr std::size_t page = 8;
  static constexpr std::size_t step_limit = 32;

  void open(cgpui::WindowRuntimeId root, cgpui::WindowRuntimeId other);
  void close();
  [[nodiscard]] bool active() const;
  [[nodiscard]] bool paused() const;
  [[nodiscard]] bool cpu_detail(CpuView view = CpuView::renderer) const;
  [[nodiscard]] std::size_t offset() const;
  [[nodiscard]] const std::deque<Entry>& entries() const; // newest first
  void pause();
  void toggle_cpu(CpuView view = CpuView::renderer);
  void scroll(int rows);
  void home();

  bool record(cgpui::WindowRuntimeId window, const cgpui::EventDispatchRecord& event,
              const cgpui::ViewInputState* input = nullptr, const cgpui::DispatchTrace* trace = nullptr);
  bool record(const cgpui::FrameSample& sample);
  bool record(const cgpui::MissedAttempt& attempt);
  bool record(const cgpui::AsyncInvalidation& request);
  bool record(Reload reload);

 private:
  cgpui::WindowRuntimeId root_{}, other_{};
  std::deque<Entry> entries_;
  std::uint64_t sequence_ = 0;
  bool paused_ = false;
  CpuView cpu_detail_ = CpuView::summary;
  std::size_t offset_ = 0;
  std::optional<InputOwners> root_input_, other_input_;
  void observe_input(cgpui::WindowRuntimeId window, const cgpui::ViewInputState* input);
  bool accepts(cgpui::WindowRuntimeId window) const;
  bool push(Entry entry);
};
} // namespace inspector
