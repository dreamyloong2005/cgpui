#include "reader_metadata_internal.hpp"

#include "cgpui/core/utf8.hpp"

#include <utility>

namespace cgpui::pdf {
namespace {

using Outline = std::vector<PdfBookmark>;

PdfResult<Outline> read_outline(PdfDocumentProvider& doc, std::uint32_t pages, std::stop_token stop) {
  auto result = doc.outline(stop);
  if (!result) return result;
  if (result->size() > 4096) return std::unexpected(PdfError::limit);
  std::size_t left = 1024 * 1024;
  std::uint32_t max_depth = 0;
  for (const auto& item : *result) {
    if (stop.stop_requested()) return std::unexpected(PdfError::cancelled);
    if (item.title.size() > left || item.title.size() > 4096 || item.depth >= 32)
      return std::unexpected(PdfError::limit);
    if (item.depth > max_depth || (item.page && *item.page >= pages) ||
        item.title.empty() || !utf8::single_line(item.title))
      return std::unexpected(PdfError::corrupt);
    left -= item.title.size();
    max_depth = item.depth + 1;
  }
  return result;
}

} // namespace

bool Reader::request_outline() {
  auto& s = *state_;
  if (!s.view.pages) return false;
  auto& status = s.view.outline;
  if (status.phase != OutlinePhase::ready) status = {.phase = OutlinePhase::loading};
  return true;
}

void Reader::clear_outline() {
  auto& s = *state_;
  s.outline_stop.request_stop();
  s.bookmarks.clear();
  s.view.outline = {};
}

std::span<const PdfBookmark> Reader::bookmarks() const { return state_->bookmarks; }

void Reader::State::load_outline() {
  if (metadata_busy || view.outline.phase != OutlinePhase::loading) return;
  const auto read = [pages = view.pages](PdfDocumentProvider& doc, std::stop_token token) {
    return read_outline(doc, pages, token);
  };
  const auto commit = [](State& s, PdfResult<Outline> result) {
    auto& status = s.view.outline;
    if (result) {
      s.bookmarks = std::move(*result);
      status.phase = OutlinePhase::ready;
    } else {
      status.phase = OutlinePhase::error;
      status.error = result.error() == PdfError::unsupported ?
          "Outline unavailable" : detail::message(result.error());
    }
  };
  if (!metadata_task(outline_stop, read, commit))
    view.outline = {OutlinePhase::error, "PDF outline worker unavailable"};
}

} // namespace cgpui::pdf
