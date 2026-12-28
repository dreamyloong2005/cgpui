#include "images_internal.hpp"
#include "cgpui/ui/runtime_context.hpp"

#include <utility>

namespace cgpui::resources {

void ImagePool::State::accept(const Work& work, ImageResult result, const WindowRuntimeContext& cx) {
  const auto key = work.demand.key;
  const auto bytes = result ? result->pixels.capacity() : 0;
  const auto accepted = queue.finish(work.ticket, bytes);
  if (work.stop.stop_requested()) {
    // A source switch may wait for the old worker to release its provider.
    if (plan.empty() && !queue.stats().active) signal(cx);
    return;
  }
  if (!accepted) fail(key, "Worker exceeded its byte reservation");
  else if (!result) fail(key, std::move(result.error()));
  else if (!insert(key, std::move(*result))) fail(key, "Invalid raster or no cache space");
  if (visible(key)) signal(cx);
}

void ImagePool::State::pump(const WindowRuntimeContext& cx) {
  while (auto work = queue.take()) {
    auto result = std::make_shared<ImageResult>(std::unexpected("Cancelled"));
    const auto priority = work->demand.priority == Priority::visible ? TaskPriority::high :
        work->demand.priority == Priority::background ? TaskPriority::low : TaskPriority::normal;
    const auto task = group.try_spawn_background_task(priority,
        [load = loader, job = *work, result,
         shutdown = group.runtime_shutdown_token()](TaskCancellationToken stop) {
          if (stop.cancellation_requested() || job.stop.stop_requested()) return;
          try {
            std::stop_source cancel;
            auto signal = [&] { cancel.request_stop(); };
            std::stop_callback replaced(job.stop, signal);
            std::stop_callback stopping(shutdown, signal);
            *result = load(job.demand.key, cancel.get_token());
          } catch (...) {
            *result = std::unexpected("Image provider failed");
          }
        },
        [weak = weak_from_this(), work = *work, result](const WindowRuntimeContext& frame) {
          if (auto self = weak.lock()) {
            (void)self->group.forget_completed_tasks();
            self->accept(work, std::move(*result), frame);
            self->pump(frame);
          }
        });
    if (!task) accept(*work, std::unexpected("Background task unavailable"), cx);
  }
}

} // namespace cgpui::resources
