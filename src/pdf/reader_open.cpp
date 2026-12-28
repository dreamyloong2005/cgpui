#include "reader_internal.hpp"
#include "cgpui/ui/runtime_context.hpp"
#include "cgpui/ui/window_runtime.hpp"

#include <utility>

namespace cgpui::pdf {

const char* detail::message(PdfError error) {
  switch (error) {
    case PdfError::backend_unavailable: return "PDF backend unavailable";
    case PdfError::io: return "Could not read the PDF";
    case PdfError::password: return "Password required";
    case PdfError::corrupt: return "Invalid or damaged PDF";
    case PdfError::limit: return "PDF size or memory limit exceeded";
    case PdfError::invalid_page: return "Invalid page number";
    case PdfError::cancelled: return "Cancelled";
    case PdfError::unsupported: return "Unsupported PDF feature";
    default: return "Could not render the page";
  }
}

PdfResult<std::uint32_t> detail::Document::replace(const ProviderFactory& factory,
    const std::filesystem::path& path, std::stop_token token) {
  provider.reset();
  if (path.empty()) return 0;
  if (!factory) return std::unexpected(PdfError::backend_unavailable);
  if (token.stop_requested()) return std::unexpected(PdfError::cancelled);
  auto fresh = factory();
  if (!fresh) return std::unexpected(fresh.error());
  if (!*fresh) return std::unexpected(PdfError::backend_unavailable);
  if (auto result = (*fresh)->open(path, token); !result) return std::unexpected(result.error());
  const auto count = (*fresh)->page_count();
  if (token.stop_requested()) return std::unexpected(PdfError::cancelled);
  if (!count) return std::unexpected(PdfError::corrupt);
  if (count > max_pages) return std::unexpected(PdfError::limit);
  provider = std::move(*fresh);
  return count;
}

void Reader::State::start(const WindowRuntimeContext& cx) {
  if (!pending) return;
  view.opening = !path.empty();
  if (running || scanning || selection.running || metadata_busy || images.stats().jobs.active) return;
  pending = false;
  // A floating owner may be retired before this single worker lane drains.
  if (!group.id().value) group = cx.runtime.create_task_group();
  cancel = std::stop_source{};
  auto result = std::make_shared<PdfResult<std::uint32_t>>(std::unexpected(PdfError::cancelled));
  auto task = group.try_spawn_background_task(TaskPriority::high,
      [doc = document, factory = factory, path = path, request = cancel, result,
       shutdown = group.runtime_shutdown_token()]
      (TaskCancellationToken stop) {
        if (stop.cancellation_requested()) return;
        std::stop_callback stopping(shutdown, [request]() mutable { request.request_stop(); });
        try {
          *result = doc->replace(factory, path, request.get_token());
        } catch (const std::bad_alloc&) {
          *result = std::unexpected(PdfError::limit);
        } catch (...) {
          *result = std::unexpected(PdfError::render_failed);
        }
      },
      [weak = weak_from_this(), generation = view.generation, result](const WindowRuntimeContext& frame) {
        if (auto s = weak.lock()) {
          (void)s->group.forget_completed_tasks();
          s->running = false;
          // Suspend can requeue the same generation before this completion.
          if (generation == s->view.generation && !s->pending) {
            s->view.opening = false;
            if (*result) s->view.pages = **result;
            else s->view.error = detail::message(result->error());
          }
          if (s->owner.value) Window(frame.runtime, s->owner).request_render();
        }
      });
  if (task) running = true;
  else {
    view.opening = false;
    view.error = "PDF worker unavailable";
  }
}

} // namespace cgpui::pdf
