#pragma once

#include "reader_internal.hpp"
#include "cgpui/ui/runtime_context.hpp"
#include "cgpui/ui/window_runtime.hpp"

#include <type_traits>
#include <utility>

namespace cgpui::pdf {

// One outstanding metadata request, independent cancellation for the
// document outline and a clicked page annotation. Neither the provider
// nor its document mutex is accessed by the foreground continuation.
template <class Read, class Commit>
bool Reader::State::metadata_task(std::stop_source& stop, Read read, Commit commit) {
  using Result = std::invoke_result_t<Read, PdfDocumentProvider&, std::stop_token>;
  stop = std::stop_source{};
  auto result = std::make_shared<Result>(std::unexpected(PdfError::cancelled));
  auto task = group.try_spawn_background_task(TaskPriority::low,
      [doc = document, request = stop, read, result,
       shutdown = group.runtime_shutdown_token()](TaskCancellationToken task_stop) {
        if (task_stop.cancellation_requested()) return;
        std::stop_callback stopping(shutdown, [request]() mutable { request.request_stop(); });
        try {
          std::lock_guard lock(doc->lane);
          if (!request.stop_requested()) *result = read(*doc->provider, request.get_token());
        } catch (const std::bad_alloc&) {
          *result = std::unexpected(PdfError::limit);
        } catch (...) {
          *result = std::unexpected(PdfError::render_failed);
        }
      },
      [weak = weak_from_this(), generation = view.generation, token = stop.get_token(),
       commit, result](const WindowRuntimeContext& frame) {
        const auto s = weak.lock();
        if (!s) return;
        (void)s->group.forget_completed_tasks();
        s->metadata_busy = false;
        // A replacement request may have the same generation as the old one.
        if (generation == s->view.generation && !token.stop_requested()) commit(*s, std::move(*result));
        if (s->owner.value) Window(frame.runtime, s->owner).request_render();
      });
  metadata_busy = static_cast<bool>(task);
  return metadata_busy;
}

} // namespace cgpui::pdf
