#include "timeline.hpp"

#include <algorithm>
#include <cmath>

namespace inspector {
using namespace cgpui;

void Timeline::open(WindowRuntimeId root, WindowRuntimeId other) {
  close();
  if (!root.value || !other.value || root == other) return;
  root_ = root;
  other_ = other;
}

void Timeline::close() {
  entries_.clear();
  sequence_ = 0;
  offset_ = 0;
  root_ = other_ = {};
  root_input_.reset();
  other_input_.reset();
  paused_ = false;
  cpu_detail_ = CpuView::summary;
}

bool Timeline::active() const { return root_.value != 0; }
bool Timeline::paused() const { return paused_; }
bool Timeline::cpu_detail(CpuView view) const { return cpu_detail_ == view; }
void Timeline::toggle_cpu(CpuView view) {
  if (active()) cpu_detail_ = cpu_detail_ == view ? CpuView::summary : view;
}
std::size_t Timeline::offset() const { return offset_; }
const std::deque<Entry>& Timeline::entries() const { return entries_; }

void Timeline::pause() {
  if (!active()) return;
  paused_ = !paused_;
  if (!paused_) {
    home();
    root_input_.reset();
    other_input_.reset();
  }
}

void Timeline::scroll(int rows) {
  if (!active()) return;
  paused_ = true;
  const auto last = entries_.size() > page ? entries_.size() - page : 0;
  offset_ = static_cast<std::size_t>(std::clamp<std::int64_t>(
      static_cast<std::int64_t>(offset_) + rows, 0, static_cast<std::int64_t>(last)));
}

void Timeline::home() { offset_ = 0; }

bool Timeline::accepts(WindowRuntimeId window) const {
  return active() && !paused_ && (window == root_ || window == other_);
}

bool Timeline::push(Entry entry) {
  if (entries_.size() == capacity) {
    // Return rows always precede their summary in the contiguous sequence.
    if (const auto* old = std::get_if<HandlerReturn>(&entries_.back().detail))
      std::get<Dispatch>(entries_[sequence_ - old->dispatch_sequence].detail).history_clipped = true;
    entries_.pop_back();
  }
  entry.sequence = ++sequence_;
  entries_.push_front(entry);
  return true;
}

bool Timeline::record(const FrameSample& sample) {
  if (!accepts(sample.key.window)) return false;
  Presented row{.frame = sample.key.present_sequence, .revision = sample.resource_revision,
                .focus = sample.input.keyboard_focus_element_owner,
                .pointer_captured = sample.input.pointer_captured, .ui_timings = sample.ui_timings};
  const auto& stats = sample.statistics;
  if (const auto& renderer = stats.renderer_frame) {
    row.set_stages(renderer->timings);
    if (!renderer->timings.saturated && stats.frame_time_ms > 0 && std::isfinite(stats.frame_time_ms))
      row.cpu_ms = stats.frame_time_ms;
    if (!renderer->submitted_draws.saturated) row.submitted = renderer->submitted_draws.total_count;
    if (!renderer->dropped_draws.saturated) row.dropped = renderer->dropped_draws.total_count;
    if (!renderer->upload_bytes.saturated) row.upload_bytes = renderer->upload_bytes.total_byte_count;
  }
  push({0, sample.key.window, row});
  observe_input(sample.key.window, &sample.input);
  return true;
}

bool Timeline::record(const MissedAttempt& attempt) {
  if (!accepts(attempt.window) || !attempt.generation || !attempt.attempt) return false;
  // Admission retries can outnumber the entire log before a surface is ready.
  // Keep their precise range, but never fold across another row or a gap.
  if (!entries_.empty() && attempt.stop == AttemptStop::not_ready && !attempt.dropped) {
    auto* run = std::get_if<AttemptRun>(&entries_.front().detail);
    if (run && run->first.stop == attempt.stop && run->first.window == attempt.window &&
        run->first.generation == attempt.generation && run->first.revision == attempt.revision &&
        run->last == attempt.attempt - 1) {
      run->last = attempt.attempt;
      return true;
    }
  }
  return push({0, attempt.window, AttemptRun{attempt, attempt.attempt}});
}

bool Timeline::record(Reload reload) {
  return active() && !paused_ && push({0, {}, reload});
}
} // namespace inspector
