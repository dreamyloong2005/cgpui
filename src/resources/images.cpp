#include "images_internal.hpp"
#include "priority_internal.hpp"
#include "cgpui/ui/runtime_context.hpp"

#include <algorithm>
#include <limits>
#include <stdexcept>
#include <utility>

namespace cgpui::resources {

ImagePool::State::State(ImageAssetId first, ImageLimits budget)
    : limits(budget), queue(limits.jobs) {
  if (!first.value || !limits.slots || limits.slots > 65536 ||
      limits.cache_lifetime_ms > 2'592'000'000ULL ||
      limits.slots - 1 > std::numeric_limits<std::uint64_t>::max() - first.value ||
      !limits.uploads_per_frame || !limits.jobs.workers || !limits.jobs.queued)
    throw std::invalid_argument("Invalid image limits");
  for (auto i = limits.slots; i; --i) free.push_back({first.value + (i - 1)});
}

ImagePool::ImagePool(ImageAssetId first, ImageLimits limits)
    : state_(std::make_shared<State>(first, limits)) {}
ImagePool::~ImagePool() {
  state_->cancel_expiry();
  (void)state_->group.retire();
}

bool ImagePool::State::visible(Key key) const {
  return std::ranges::any_of(plan, [key](const Demand& request) {
    return request.key == key && detail::on_screen(request.priority);
  });
}

void ImagePool::State::fail(Key key, std::string reason) {
  if (visible(key)) errors[key] = reason.empty() ? "Load failed" : std::move(reason);
  ++counters.failures;
}

void ImagePool::State::schedule() {
  std::vector<Demand> misses;
  admitted.clear();
  std::size_t bytes = 0, count = 0;
  for (const auto& request : plan) {
    const auto key = request.key;
    const bool required = detail::on_screen(request.priority);
    const auto it = cache.find(key);
    if (!request.decoded_bytes || request.decoded_bytes > limits.jobs.decoded_bytes ||
        request.read_bytes > limits.jobs.read_bytes || request.decoded_bytes > limits.upload_bytes ||
        (it != cache.end() && it->second.image.bitmap.pixels.capacity() > request.decoded_bytes) ||
        request.decoded_bytes > limits.cache_bytes - bytes || count == limits.slots) {
      if (required) fail(key, "Image budget exceeded");
      else ++counters.dropped;
      continue;
    }
    bytes += request.decoded_bytes;
    ++count;
    admitted.insert(key);
    if (errors.contains(key)) continue;
    if (it == cache.end()) misses.push_back(request);
    else {
      if (required) it->second.accessed = ++clock;
      ++counters.hits;
    }
  }
  queue.replace(misses);
}

void ImagePool::update(const WindowRuntimeContext& cx, std::span<const Demand> working_set, Loader load) {
  auto& s = *state_;
  if (s.expired) reset();
  s.grant.reset();
  s.bind_owner(cx);
  s.layout_frame = cx.frame_index;
  if (s.refresh || !std::ranges::equal(s.plan, working_set)) {
    std::vector<Demand> next;
    std::size_t dropped = 0;
    for (auto level : detail::service_order) {
      for (const auto& item : working_set) {
        if (item.priority != level || std::ranges::find(next, item.key, &Demand::key) != next.end())
          continue;
        if (next.size() >= s.limits.jobs.queued) { ++dropped; continue; }
        next.push_back(item);
      }
    }
    if (s.refresh || s.plan != next) {
      s.counters.dropped += dropped;
      // A timed snapshot also covers failed visible requests. A neighbour
      // entering the viewport isn't a retry. Re-evaluate budget rejections
      // (never admitted), changed reservations and explicit retries.
      if (s.refresh || !s.limits.cache_lifetime_ms) s.errors.clear();
      else std::erase_if(s.errors, [&](const auto& failure) {
        const auto key = failure.first;
        const auto old = std::ranges::find(s.plan, key, &Demand::key);
        return !s.admitted.contains(key) || old == s.plan.end() ||
               std::ranges::find(next, *old) == next.end();
      });
      s.refresh = false;
      s.plan = std::move(next);
      s.loader = std::move(load);
      s.schedule();
      s.pump(cx);
    }
  }
  // Layout can run many times before the surface admits a paint. Arm a
  // continuation here; only a flush that made progress may schedule it.
  UploadBudget local{s.limits.upload_bytes, s.limits.uploads_per_frame};
  if (s.plan_uploads(local)) s.upload_wake.reset();
  else s.upload_wake = cx.current_window();
  // Platform timer registration may synchronously re-enter this pool.
  if (!s.plan.empty() && s.limits.cache_lifetime_ms) s.arm_expiry(cx);
}

std::string ImagePool::error(Key key) const {
  auto it = state_->errors.find(key);
  return it == state_->errors.end() ? std::string{} : it->second;
}

ImageStats ImagePool::stats() const {
  const auto& s = *state_;
  auto result = s.counters;
  result.jobs = s.queue.stats();
  result.entries = s.cache.size();
  for (const auto& request : s.plan) {
    if (!detail::on_screen(request.priority)) break;
    ++result.visible;
    if (find(request.key)) ++result.ready;
  }
  return result;
}

bool ImagePool::settled() const {
  const auto now = stats();
  return !now.jobs.active && !now.jobs.queued &&
         now.ready + state_->errors.size() == now.visible;
}

void ImagePool::retry() { state_->refresh = true; }

void ImagePool::reset() {
  auto& s = *state_;
  s.grant.reset();
  s.upload_wake.reset();
  s.queue.reset();
  s.loader = {};
  s.plan.clear();
  s.admitted.clear();
  s.errors.clear();
  while (!s.cache.empty()) s.evict(s.cache.begin());
  retry();
  s.cancel_expiry();
}

} // namespace cgpui::resources
