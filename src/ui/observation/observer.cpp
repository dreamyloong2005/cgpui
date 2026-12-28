#include "observer_state_internal.hpp"
#include "dispatch_internal.hpp"
#include "flex_trace_internal.hpp"
#include "grid_trace_internal.hpp"
#include "paint_trace_internal.hpp"
#include "placement_trace_internal.hpp"
#include "../runtime_state_internal.hpp"
#include "cgpui/renderer/renderer_frame.hpp"

#include <algorithm>
#include <atomic>
#include <stdexcept>

namespace cgpui {
namespace {
std::atomic<std::uint64_t> next_session{1};
} // namespace

FrameObserver::State::State(ObservationLimits limits)
    : limits_(limits), session_(next_session.fetch_add(1, std::memory_order_relaxed)) {}

// A draw can fail, re-enter a newer draw or retire its window. Never keep a
// reference into the window map across application or platform callbacks.
class FrameObserver::State::Transaction final : public detail::FrameTransaction {
 public:
  Transaction(State& state, FrameKey key, WindowSample& slot)
      : state_(state), key_(key), revision_(state.resource_revision),
        attempt_(++slot.attempt), epoch_(state.attempts.epoch()),
        timing_epoch_(state.timing_epoch), capture_(slot.capture.pending()) {
    if (state.timing_enabled) timing.enable();
    if (state.limits_.max_grid_tracks) {
      grids_ = std::make_unique<detail::GridTrace>(state.limits_);
      grid_observer = grids_.get();
    }
    if (state.limits_.max_flex_items) {
      flexes_ = std::make_unique<detail::FlexTrace>(state.limits_);
      flex_observer = flexes_.get();
    }
    if (grids_ || flexes_)
      placements_ = std::make_unique<detail::PlacementTrace>(state.limits_.max_nodes, flexes_.get(), grids_.get());
  }

  ~Transaction() override {
    if (auto* slot = current()) {
      slot->status = ObservationStatus::failed;
      missed(stop_);
    }
  }

  void stage(const detail::ObservationSource& source) override {
    auto* slot = current();
    if (!slot) return;
    stop_ = AttemptStop::render;
    slot->collecting_tags = false;
    if (slot->overflow) return;
    auto tags = std::move(slot->tags);
    auto frame = std::make_shared<FrameSample>();
    frame->key = key_;
    frame->resource_revision = revision_;
    frame->viewport = source.viewport;
    frame->scale = source.scale;
    frame->input = source.input;
    frame->backend = source.renderer.backend_info();
    if (detail::NodeCollector(*frame, state_.limits_, tags, grids_.get(), flexes_.get()).collect(source)) {
      pending_ = std::move(frame);
    }
    grid_observer = nullptr;
    flex_observer = nullptr;
    placements_.reset();
    grids_.reset();
    flexes_.reset();
  }

  void not_ready() override {
    stop_ = AttemptStop::not_ready;
    capture_.not_ready();
  }
  void begin_paint(PaintList& list) override {
    if (pending_) detail::PaintTrace::enable(list, state_.limits_.max_paint_commands);
  }
  void before_present(RenderFrame& frame, PaintList& list) override {
    stop_ = AttemptStop::present;
    if (pending_) detail::PaintTrace::finish(list, *pending_);
    if (current()) capture_.before_present(frame, pending_.get());
  }
  void after_present(const Renderer& renderer) override {
    stop_ = AttemptStop::after_present;
    if (current()) capture_.after_present(renderer);
  }
  void publish(const FrameStatistics& statistics) override {
    auto* slot = current();
    if (!slot || statistics.present_count != 1) return;
    ++slot->sequence;
    if (!pending_) {
      slot->status = ObservationStatus::limit_exceeded;
      missed(AttemptStop::sample_limit);
      return;
    }
    pending_->statistics = statistics;
    if (state_.timing_enabled && timing_epoch_ == state_.timing_epoch)
      pending_->ui_timings = timing.result();
    slot->latest = std::move(pending_);
    capture_.publish(slot->latest);
    slot->status = ObservationStatus::ready;
  }

 private:
  void missed(AttemptStop stop) const noexcept {
    state_.attempts.push(epoch_, {key_.window, key_.generation, attempt_, revision_, stop, 0}, state_.order);
  }
  WindowSample* current() const {
    auto* slot = state_.find(key_.window);
    return slot && slot->generation == key_.generation && slot->attempt == attempt_ &&
           slot->status == ObservationStatus::pending ? slot : nullptr;
  }
  State& state_;
  FrameKey key_;
  const std::uint64_t revision_;
  const std::uint64_t attempt_, epoch_, timing_epoch_;
  AttemptStop stop_ = AttemptStop::before_stage;
  detail::CaptureAttempt capture_;
  std::unique_ptr<detail::GridTrace> grids_;
  std::unique_ptr<detail::FlexTrace> flexes_;
  std::unique_ptr<detail::PlacementTrace> placements_;
  std::shared_ptr<FrameSample> pending_;
};

std::unique_ptr<detail::FrameTransaction> FrameObserver::State::begin(WindowRuntimeId id) {
  if (!attached || excluded_.contains(id.value)) return {};
  auto& slot = windows_[id.value];
  if (!slot.generation) slot.generation = ++next_generation_;
  slot.status = ObservationStatus::pending;
  slot.latest.reset();
  slot.tags.clear();
  slot.tag_bytes = 0;
  slot.collecting_tags = true;
  slot.overflow = false;
  return std::make_unique<Transaction>(*this,
      FrameKey{session_, id, slot.generation, slot.sequence + 1}, slot);
}

std::shared_ptr<detail::CaptureRequest> FrameObserver::State::enqueue(
    WindowRuntimeId id, Size size, RendererBackendInfo device) {
  if (excluded_.contains(id.value)) return {};
  auto& slot = windows_[id.value];
  if (!slot.generation) slot.generation = ++next_generation_;
  return slot.capture.enqueue({++next_capture_, {session_, id, slot.generation, slot.sequence + 1}},
                              size, std::move(device), limits_.max_capture_bytes);
}

void FrameObserver::exclude_window(WindowRuntimeId window) { state_->exclude(window); }

void FrameObserver::set_resource_revision(std::uint64_t revision) {
  state_->resource_revision = revision;
}

void FrameObserver::set_ui_timing(bool enabled) {
  if (state_->timing_enabled == enabled) return;
  state_->timing_enabled = enabled;
  ++state_->timing_epoch;
}

void FrameObserver::set_attempt_limit(std::size_t entries) { state_->attempts.configure(entries); }

std::optional<MissedAttempt> FrameObserver::take_missed_attempt() {
  return state_->attempts.take();
}

void FrameObserver::set_dispatch_limit(std::size_t steps) {
  const auto limit = std::min(steps, DispatchTrace::max_steps);
  if (limit != state_->dispatch.limit) state_->dispatch = {limit, state_->dispatch.epoch + 1};
}

std::shared_ptr<const DispatchTrace> FrameObserver::dispatch_trace(
    const WindowRuntimeContext& context) const {
  const auto* scope = context.runtime.state_->diagnostics.dispatch_;
  return scope ? scope->read(context, *state_) : nullptr;
}

CaptureTicket FrameObserver::request_capture(WindowRuntime& runtime, WindowRuntimeId window) {
  CaptureTicket ticket;
  if (!observes(runtime)) return ticket;
  const auto* record = runtime.window_runtime_record(window);
  if (!record || !record->active || !record->renderer || !record->window ||
      (window != runtime.root_window_runtime_id() && !runtime.find_view(record->root_view_id))) {
    return ticket;
  }
  ticket.request_ = state_->enqueue(window, record->framebuffer_size, record->renderer->backend_info());
  if (ticket.status() == CaptureStatus::pending) runtime.request_render_for_window(window);
  return ticket;
}

void FrameObserver::State::tag(WindowRuntimeId window, ElementId element, std::string_view key) {
  auto* slot = find(window);
  if (!slot || !slot->collecting_tags || slot->status != ObservationStatus::pending ||
      slot->overflow || !element.value || key.empty()) return;
  if (slot->tags.contains(element.value)) return;
  if (slot->tags.size() >= limits_.max_nodes ||
      key.size() > limits_.max_string_bytes - slot->tag_bytes) {
    slot->overflow = true;
    return;
  }
  slot->tags.emplace(element.value, key);
  slot->tag_bytes += key.size();
}

FrameObserver::FrameObserver(WindowRuntime& runtime, ObservationLimits limits) {
  auto& slot = runtime.state_->diagnostics.observation_;
  if (auto current = slot.lock(); current && current->attached)
    throw std::logic_error("WindowRuntime already has a FrameObserver");
  state_ = std::make_shared<State>(limits);
  slot = state_;
}

FrameObserver::~FrameObserver() {
  state_->attached = false;
  state_->reset();
}

bool FrameObserver::observes(const WindowRuntime& runtime) const {
  return runtime.state_->diagnostics.observation_.lock() == state_;
}

ObservationStatus FrameObserver::status(WindowRuntimeId window) const {
  const auto* slot = state_->find(window);
  return slot ? slot->status : ObservationStatus::unavailable;
}

std::shared_ptr<const FrameSample> FrameObserver::latest(WindowRuntimeId window) const {
  const auto* slot = state_->find(window);
  return slot ? slot->latest : nullptr;
}

std::shared_ptr<const NodeSample> FrameObserver::resolve(NodeHandle handle) const {
  auto frame = latest(handle.frame.window);
  if (!frame || frame->key != handle.frame || handle.index >= frame->nodes.size()) return {};
  const auto* node = &frame->nodes[handle.index];
  return {std::move(frame), node};
}

} // namespace cgpui
