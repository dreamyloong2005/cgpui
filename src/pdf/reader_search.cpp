#include "reader_internal.hpp"

#include "cgpui/core/utf8.hpp"
#include "cgpui/ui/runtime_context.hpp"
#include "cgpui/ui/window_runtime.hpp"

#include <utility>

namespace cgpui::pdf {
namespace {

struct Batch {
  detail::SearchScan scan;
  PdfResult<std::optional<detail::SearchHit>> hit = std::unexpected(PdfError::cancelled);
  std::vector<Rect> highlights;

  void locate(PdfDocumentProvider& doc, std::size_t length, std::stop_token token) try {
    if (!hit || !*hit || token.stop_requested()) return;
    const auto [page, start] = **hit;
    auto rects = doc.text_bounds(page, start, start + length, token);
    if (!rects || rects->size() > 256) return;
    for (const auto& rect : *rects) {
      const auto [x, y] = rect.origin;
      const auto [w, h] = rect.size;
      if (x >= 0 && y >= 0 && w > 0 && h > 0 && x + w <= 1 && y + h <= 1)
        highlights.push_back(rect);
    }
  } catch (...) {
    // Optional geometry must never turn a valid text hit into a failure.
    highlights.clear();
  }
};

} // namespace

bool Reader::find(std::string_view query, bool previous) {
  auto& s = *state_;
  auto& status = s.view.search;
  if (!s.view.pages || s.drag || query.empty() || query.size() > 4096 ||
      !utf8::single_line(query)) return false;
  const bool pending = status.phase == SearchPhase::searching && s.query == query;
  if (pending && s.scan.previous == previous) return true;
  std::optional<std::size_t> after;
  if (pending) after = s.scan.after;
  if (status.phase == SearchPhase::match && status.page == s.view.page && s.query == query)
    after = status.byte_offset;
  // The caller may have borrowed query from selected_text() or pending_link().
  s.query.assign(query);
  s.clear_link();
  clear_selection();
  s.highlights.clear();
  s.search_stop.request_stop();
  s.scan = {.start = s.view.page, .pages = s.view.pages, .previous = previous, .after = after};
  status = {.phase = SearchPhase::searching};
  return true;
}

void Reader::State::clear_search() {
  search_stop.request_stop();
  view.search = {};
  query.clear();
  highlights.clear();
  scan = {};
}

void Reader::clear_search() { state_->clear_search(); }

void Reader::State::search_batch() {
  if (scanning || selection.running || view.search.phase != SearchPhase::searching) return;
  // One outstanding batch. A newer query can replace the pending cursor
  // immediately, but cannot enter the provider while the old batch drains.
  auto batch = std::make_shared<Batch>();
  batch->scan = scan;
  search_stop = std::stop_source{};
  auto task = group.try_spawn_background_task(TaskPriority::low,
      [doc = document, query = query, request = search_stop, batch,
       shutdown = group.runtime_shutdown_token()](TaskCancellationToken stop) {
        if (stop.cancellation_requested()) return;
        std::stop_callback stopping(shutdown, [request]() mutable { request.request_stop(); });
        try {
          std::lock_guard lock(doc->lane);
          batch->hit = detail::scan_batch(*doc->provider, batch->scan, query, request.get_token());
          batch->locate(*doc->provider, query.size(), request.get_token());
        } catch (const std::bad_alloc&) {
          batch->hit = std::unexpected(PdfError::limit);
        } catch (...) {
          batch->hit = std::unexpected(PdfError::render_failed);
        }
      },
      [weak = weak_from_this(), generation = view.generation, token = search_stop.get_token(),
       batch](const WindowRuntimeContext& frame) {
        const auto s = weak.lock();
        if (!s) return;
        (void)s->group.forget_completed_tasks();
        s->scanning = false;
        // The provider can still return success after a cancellation.
        if (!token.stop_requested() && s->view.generation == generation) {
          auto& status = s->view.search;
          s->scan = batch->scan;
          status.scanned = s->scan.scanned;
          if (!batch->hit) {
            status.phase = SearchPhase::error;
            status.error = detail::message(batch->hit.error());
          } else if (const auto& hit = *batch->hit) {
            status.phase = SearchPhase::match;
            status.byte_offset = hit->byte_offset;
            s->highlights = std::move(batch->highlights);
            status.rectangles = s->highlights.size();
            status.page = s->view.page = hit->page;
            s->view.page_offset = 0;
            s->invalidate();
          } else if (status.scanned == s->view.pages) {
            status.phase = s->scan.has_text ? SearchPhase::not_found : SearchPhase::no_text;
          }
        }
        // Also wake a replacement search or document waiting for this one.
        if (s->owner.value) Window(frame.runtime, s->owner).request_render();
      });
  if (task) scanning = true;
  else {
    view.search.phase = SearchPhase::error;
    view.search.error = "PDF search worker unavailable";
  }
}

} // namespace cgpui::pdf
