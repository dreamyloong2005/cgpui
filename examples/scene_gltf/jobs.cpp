#include "jobs.hpp"

#include "cgpui/app/window.hpp"
#include "cgpui/ui/runtime_context.hpp"
#include "cgpui/ui/task_group.hpp"
#include "cgpui/ui/window_runtime.hpp"

#include <utility>

namespace lab::model {
namespace {
using namespace cgpui;
using namespace cgpui::resources;
constexpr std::size_t mib = 1024 * 1024;
constexpr std::size_t input_limit = 18 * mib + 28;
// Packed geometry, object ranges and atlas, not process peak RSS.
constexpr std::size_t result_limit = 52 * mib;

auto failed(const char* why) {
  return std::unexpected(Error{ErrorCode::asset_io_failed, why});
}
} // namespace

struct ModelJobs::State : std::enable_shared_from_this<State> {
  TaskGroup group;
  WindowRuntimeId owner{};
  Queue queue{{.workers = 1, .queued = 1, .read_bytes = input_limit, .decoded_bytes = result_limit}};
  Key revision = 0;
  Load next;
  std::optional<LoadResult> ready;

  void finish(const Work& work, LoadResult result, const WindowRuntimeContext& cx) {
    const auto bytes = result && *result ? (*result)->retained_bytes() : 0;
    const bool accepted = queue.finish(work.ticket, bytes);
    if (work.stop.stop_requested() || work.demand.key != revision) return;
    if (!accepted) result = failed("Model exceeded its output reservation");
    if (result && !*result) result = failed("Empty model");
    ready.emplace(std::move(result));
    const Window target(cx.runtime, owner);
    if (target.active()) target.request_render();
  }

  void start(const WindowRuntimeContext& cx) {
    auto work = queue.take();
    if (!work) return;
    auto result = std::make_shared<LoadResult>(failed("Load cancelled"));
    auto task = group.try_spawn_background_task(TaskPriority::normal,
        [load = std::move(next), work = *work, result, shutdown = group.runtime_shutdown_token()]
        (TaskCancellationToken task_stop) {
          if (task_stop.cancellation_requested() || work.stop.stop_requested()) return;
          try {
            std::stop_source cancel;
            auto stop = [&] { cancel.request_stop(); };
            std::stop_callback replaced(work.stop, stop);
            std::stop_callback stopping(shutdown, stop);
            if (!cancel.stop_requested()) *result = load(cancel.get_token());
          } catch (...) {
            *result = failed("Failed to prepare model");
          }
        },
        [weak = weak_from_this(), work = *work, result](const WindowRuntimeContext& frame) {
          if (auto self = weak.lock()) {
            // This private group never hands task handles to the viewer.
            (void)self->group.forget_completed_tasks();
            self->finish(work, std::move(*result), frame);
            self->start(frame);
          }
        });
    if (!task) finish(*work, failed("Background task unavailable"), cx);
  }
};

ModelJobs::ModelJobs() : state_(std::make_shared<State>()) {}
ModelJobs::~ModelJobs() {
  cancel();
  (void)state_->group.retire();
}

void ModelJobs::replace(const WindowRuntimeContext& cx, Load load) {
  auto& s = *state_;
  s.ready.reset();
  // A superseded request must still release its ticket after its window
  // closes. Only the latest requester owns the completion redraw.
  if (!s.group.id().value) s.group = cx.runtime.create_task_group();
  s.owner = cx.current_window().runtime_id();
  s.next = std::move(load);
  const Demand demand{++s.revision, Priority::visible, input_limit, result_limit};
  if (!s.queue.replace({&demand, 1})) {
    s.next = {};
    s.ready.emplace(failed("Model request refused"));
  } else {
    s.start(cx);
  }
  cx.request_render();
}

void ModelJobs::cancel() {
  state_->queue.reset();
  state_->next = {};
  state_->ready.reset();
}

std::optional<LoadResult> ModelJobs::take() { return std::exchange(state_->ready, {}); }
QueueStats ModelJobs::stats() const { return state_->queue.stats(); }

} // namespace lab::model
