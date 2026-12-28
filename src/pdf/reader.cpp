#include "reader_internal.hpp"

#include <algorithm>
#include <cmath>
#include <utility>

namespace cgpui::pdf {

Reader::State::State(ImageAssetId first, ProviderFactory make)
    : factory(std::move(make)),
      images(first, {.jobs = {.workers = 1, .queued = detail::image_slots, .decoded_bytes = detail::page_bytes},
                     .cache_bytes = 3 * detail::page_bytes, .slots = detail::image_slots,
                     .upload_bytes = detail::page_bytes, .uploads_per_frame = 1}) {}

Reader::State::~State() {
  cancel.request_stop();
  search_stop.request_stop();
  selection.stop.request_stop();
  outline_stop.request_stop();
  link_stop.request_stop();
  // A cancelled open, search or metadata job cannot retire itself via its
  // weak completion once the reader is gone. No task handles escape.
  (void)group.retire();
}

Reader::Reader(ImageAssetId first, ProviderFactory factory)
    : state_(std::make_shared<State>(first, std::move(factory))) {}
Reader::~Reader() = default;

void Reader::State::invalidate() {
  current = 0;
  if (selection.keys && selection.result.head.count && selection.head.page == view.page) {
    selection.reveal = true;
    view.page_offset = 0;
  }
  papers.count = 0;
  clear_link();
  if (!highlights.empty()) view.page_offset = 0;
  layers.clear();
  view.ready = false;
  view.page_bounds = {};
  offset = {};
}

void Reader::open(std::filesystem::path path) {
  auto& s = *state_;
  s.clear_link();
  clear_outline();
  clear_selection();
  s.clear_search();
  s.cancel.request_stop();
  s.images.reset();
  set_thumbnails(0, 0);
  s.path = std::move(path);
  s.pending = true;
  s.view = {.generation = s.view.generation + 1, .opening = !s.path.empty()};
  s.invalidate();
}

void Reader::close() { open({}); }

bool Reader::go_to(std::uint32_t page) {
  auto& s = *state_;
  if (page >= s.view.pages || (page == s.view.page && !s.view.page_offset)) return false;
  clear_selection();
  s.clear_search();
  s.view.page = page;
  s.view.page_offset = 0;
  s.invalidate();
  return true;
}

void Reader::set_continuous(bool enabled) {
  auto& s = *state_;
  if (s.view.continuous == enabled) return;
  s.view.continuous = enabled;
  s.view.page_offset = 0;
  s.invalidate();
}

bool Reader::State::scroll(detail::Flow from, double pixels) {
  if (!view.continuous || !view.pages || !bounds.size.height || !std::isfinite(pixels)) return false;
  const auto next = detail::advance(from, view.pages, pixels, bounds.size.height, view.zoom);
  if (next.page == view.page && next.fraction == view.page_offset) return false;
  view.page = next.page;
  papers.count = 0;
  clear_link();
  view.page_offset = next.fraction;
  view.ready = false;
  view.page_bounds = {};
  layers.clear();
  return true;
}

bool Reader::scroll_by(double pixels) {
  auto& s = *state_;
  if (!s.scroll({s.view.page, s.view.page_offset}, pixels)) return false;
  if (s.selection.keyboard_active() && s.view.selection.phase == SelectionPhase::loading) clear_selection();
  s.selection.reveal = false;
  s.clear_search();
  return true;
}

bool Reader::zoom_by(int steps) {
  auto& s = *state_;
  const auto zoom = std::clamp(s.view.zoom + 25 * std::clamp(steps, -14, 14), 50, 400);
  if (!s.view.pages || s.view.zoom == zoom) return false;
  s.view.zoom = zoom;
  s.invalidate();
  return true;
}

void Reader::rotate() {
  auto& s = *state_;
  if (!s.view.pages) return;
  s.view.rotation = (s.view.rotation + 90) % 360;
  s.invalidate();
}

void Reader::reset_view() {
  auto& s = *state_;
  s.view.zoom = 100;
  s.view.rotation = 0;
  s.view.page_offset = 0;
  s.invalidate();
}

void Reader::retry() {
  auto& s = *state_;
  if (!s.view.error.empty()) open(s.path);
  else s.images.retry();
}

void Reader::request_upload() {
  state_->images.request_upload();
  state_->view.ready = false;
}

void Reader::reserve_uploads(resources::UploadBudget& remaining) {
  state_->images.reserve_uploads(remaining);
}

ReaderStatus Reader::status() const {
  const auto& s = *state_;
  auto result = s.view;
  result.images = s.images.stats();
  result.thumbnails = thumbnail_status();
  if (s.current) result.error = s.images.error(s.current);
  return result;
}

} // namespace cgpui::pdf
