#include "reader_link_policy_internal.hpp"
#include "reader_metadata_internal.hpp"

namespace cgpui::pdf {
namespace {

struct Hit {
  LinkPhase phase = LinkPhase::no_link;
  std::string uri;
};

PdfResult<Hit> inspect(PdfDocumentProvider& doc, std::uint32_t page, Point at, std::stop_token stop) {
  auto links = doc.links(page, stop);
  if (!links) return std::unexpected(links.error());
  if (links->size() > 2048) return std::unexpected(PdfError::limit);
  std::size_t remaining = 1024 * 1024;
  Hit hit;
  // Check the complete list, not just the first match: overlapping
  // actions are ambiguous, and a later item can exceed the page budget.
  for (auto& link : *links) {
    if (stop.stop_requested()) return std::unexpected(PdfError::cancelled);
    if (link.uri.size() >= remaining || link.uri.size() >= 8192)
      return std::unexpected(PdfError::limit);
    remaining -= link.uri.size() + 1;
    const auto [x, y] = link.bounds.origin;
    const auto [w, h] = link.bounds.size;
    if (!(x >= 0 && y >= 0 && x + w <= 1 && y + h <= 1 && x + w > x && y + h > y))
      return std::unexpected(PdfError::corrupt);
    if (!contains(link.bounds, at)) continue;
    if (hit.phase != LinkPhase::no_link || !detail::allowed_https_link(link.uri))
      hit = {LinkPhase::blocked};
    else hit = {LinkPhase::confirm, std::move(link.uri)};
  }
  return hit;
}

} // namespace

void Reader::State::clear_link() {
  if (view.links.phase == LinkPhase::idle && link_uri.empty()) return;
  link_stop.request_stop();
  link_uri.clear();
  view.links = {};
}

void Reader::clear_link() { state_->clear_link(); }

std::string_view Reader::pending_link() const { return state_->link_uri; }

bool Reader::inspect_link(Point position) {
  auto& s = *state_;
  s.clear_link();
  if (!s.view.pages || s.drag || s.selection.dragging) return false;
  const auto hit = s.papers.hit(position, s.bounds, s.view.rotation, false);
  if (!hit) return false;
  if (s.view.search.phase == SearchPhase::searching) s.clear_search();
  s.link_point = hit->at;
  s.view.links = {.phase = LinkPhase::checking, .page = hit->page};
  return true;
}

void Reader::State::load_link() {
  if (metadata_busy || view.links.phase != LinkPhase::checking) return;
  const auto read = [page = view.links.page, at = link_point](PdfDocumentProvider& doc, std::stop_token token) {
    return inspect(doc, page, at, token);
  };
  const auto commit = [](State& s, PdfResult<Hit> hit) {
    auto& status = s.view.links;
    if (hit) {
      status.phase = hit->phase;
      s.link_uri = std::move(hit->uri);
    } else {
      status.phase = LinkPhase::error;
      status.error = detail::message(hit.error());
    }
  };
  if (!metadata_task(link_stop, read, commit)) {
    view.links.phase = LinkPhase::error;
    view.links.error = "PDF link worker unavailable";
  }
}

} // namespace cgpui::pdf
