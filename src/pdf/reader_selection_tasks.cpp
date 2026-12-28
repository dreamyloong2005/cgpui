#include "reader_internal.hpp"
#include "cgpui/ui/runtime_context.hpp"
#include "cgpui/ui/window_runtime.hpp"

#include <algorithm>
#include <utility>

namespace cgpui::pdf {

struct detail::SelectionCache {
  std::uint32_t first = 0;
  std::vector<PdfTextLayer> pages;

  PdfResult<SelectionResult> read(Document& doc, PageTarget anchor, PageTarget head,
                                  std::stop_token stop, std::optional<BoxRange> keys) {
    const auto begin = std::min(anchor.page, head.page);
    const auto count = std::max(anchor.page, head.page) - begin + 1;
    if (count > selection_pages) return std::unexpected(PdfError::limit);
    if (first != begin || pages.size() != count) {
      // Retain overlapping pages but never hold two full page sets.
      std::vector<PdfTextLayer> next(count);
      for (auto i = begin; i < begin + count; ++i)
        if (i >= first && i - first < pages.size()) next[i - begin] = std::move(pages[i - first]);
      const auto old_first = first;
      const auto old_size = pages.size();
      pages = std::move(next);
      first = begin;
      for (auto i = begin; i < begin + count; ++i) {
        if (i >= old_first && i - old_first < old_size) continue;
        if (stop.stop_requested()) return std::unexpected(PdfError::cancelled);
        // Release the lane between extractions so a visible raster can run.
        auto layer = [&]() -> PdfResult<PdfTextLayer> {
          std::lock_guard lock(doc.lane);
          if (stop.stop_requested()) return std::unexpected(PdfError::cancelled);
          return doc.provider->text_layer(i, stop);
        }();
        if (!layer) return std::unexpected(layer.error());
        if (layer->text.size() > selection_bytes || layer->boxes.size() > selection_boxes)
          return std::unexpected(PdfError::limit);
        pages[i - first] = std::move(*layer);
      }
    }
    return select_range(pages, anchor, head, stop, keys);
  }
};

void Reader::State::select_batch() {
  auto& pick = selection;
  if (!pick.queued || pick.running || scanning) return;
  pick.queued = false;
  if (!pick.cache) pick.cache = std::make_shared<detail::SelectionCache>();
  pick.stop = std::stop_source{};
  auto result = std::make_shared<PdfResult<detail::SelectionResult>>(std::unexpected(PdfError::cancelled));
  auto task = group.try_spawn_background_task(TaskPriority::normal,
      [doc = document, cache = pick.cache, a = pick.anchor, b = pick.head, keys = pick.keys, result,
       request = pick.stop, shutdown = group.runtime_shutdown_token()](TaskCancellationToken stop) {
        if (stop.cancellation_requested()) return;
        std::stop_callback stopping(shutdown, [request]() mutable { request.request_stop(); });
        try {
          *result = cache->read(*doc, a, b, request.get_token(), keys);
        } catch (const std::bad_alloc&) {
          *result = std::unexpected(PdfError::limit);
        } catch (...) {
          *result = std::unexpected(PdfError::render_failed);
        }
        // A failed partial layer set must not turn into a valid empty page
        // on the next move. Retain no data across a permission failure.
        if (!*result) cache->pages.clear();
      },
      [weak = weak_from_this(), generation = view.generation, token = pick.stop.get_token(),
       result](const WindowRuntimeContext& frame) {
        const auto s = weak.lock();
        if (!s) return;
        (void)s->group.forget_completed_tasks();
        auto& current = s->selection;
        current.running = false;
        // Moves during one extraction replace the pending endpoint. Let
        // that extraction fill the gesture cache, but never publish its hit.
        if (!token.stop_requested() && !current.queued && generation == s->view.generation) {
          auto& status = s->view.selection;
          if (!*result) {
            status.phase = SelectionPhase::error;
            status.error = result->error() == PdfError::unsupported ?
                "Text selection unavailable" : detail::message(result->error());
          } else if ((*result)->text.empty()) status.phase = SelectionPhase::no_text;
          else {
            current.result = std::move(**result);
            status.bytes = current.result.text.size();
            for (const auto& page : current.result.pages) status.rectangles += page.boxes.size();
            status.phase = SelectionPhase::ready;
          }
          s->finish_keys();
        }
        if (s->owner.value) Window(frame.runtime, s->owner).request_render();
      });
  if (!pick.dragging && !pick.keyboard_active()) pick.cache.reset();
  if (task) pick.running = true;
  else {
    view.selection.phase = SelectionPhase::error;
    view.selection.error = "PDF selection worker unavailable";
    finish_keys();
  }
}

} // namespace cgpui::pdf
