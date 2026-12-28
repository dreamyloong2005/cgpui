#include "images_internal.hpp"
#include "priority_internal.hpp"
#include "cgpui/renderer/image_cache_age.hpp"
#include "cgpui/ui/paint.hpp"

#include <algorithm>
#include <utility>

namespace cgpui::resources {

bool ImagePool::State::Entry::available(int frame) const {
  return uploaded && !image_cache_replay_due(paint_frame, frame);
}

void ImagePool::State::evict(Cache::iterator entry) {
  const auto& image = entry->second.image;
  if (entry->second.uploaded) retired.push_back(image.id);
  free.push_back(image.id);
  counters.resident -= image.bitmap.pixels.capacity();
  ++counters.evicted;
  cache.erase(entry);
}

bool ImagePool::State::insert(Key key, DecodedImageBitmap bitmap) {
  const auto bytes = bitmap.pixels.capacity();
  if (!bitmap.width || !bitmap.height || bitmap.width > 8192 || bitmap.height > 8192 ||
      bitmap.stride != 4 * bitmap.width || bitmap.pixels.size() != bitmap.stride * bitmap.height ||
      bitmap.format != ImageFormat::rgba8_unorm || bytes > limits.cache_bytes ||
      cache.contains(key)) return false;
  while (free.empty() || bytes > limits.cache_bytes - counters.resident) {
    auto victim = cache.end();
    for (auto it = cache.begin(); it != cache.end(); ++it) {
      if (admitted.contains(it->first)) continue;
      if (victim == cache.end() || it->second.accessed < victim->second.accessed)
        victim = it;
    }
    if (victim == cache.end()) return false;
    evict(victim);
  }
  const auto id = free.back();
  free.pop_back();
  const Size size{static_cast<float>(bitmap.width), static_cast<float>(bitmap.height)};
  cache.emplace(key, Entry{ImageAsset{id, size, std::move(bitmap)}, ++clock});
  counters.resident += bytes;
  counters.peak_resident = std::max(counters.peak_resident, counters.resident);
  return true;
}

void ImagePool::request_upload() {
  for (auto& [_, entry] : state_->cache) entry.uploaded = false;
}

bool ImagePool::State::plan_uploads(UploadBudget& remaining) const {
  for (const auto& request : plan) {
    if (!detail::on_screen(request.priority)) break;
    const auto it = cache.find(request.key);
    if (it == cache.end() || it->second.available(layout_frame) || errors.contains(request.key)) continue;
    const auto bytes = it->second.image.bitmap.pixels.size();
    if (!remaining.slots || bytes > remaining.bytes) return false;
    --remaining.slots;
    remaining.bytes -= bytes;
  }
  return true;
}

void ImagePool::reserve_uploads(UploadBudget& remaining) {
  auto& s = *state_;
  const UploadBudget cap{std::min(remaining.bytes, s.limits.upload_bytes),
                         std::min(remaining.slots, s.limits.uploads_per_frame)};
  auto left = cap;
  if (!s.plan_uploads(left)) {
    // Count only contention that would not already be handled by update().
    UploadBudget local{s.limits.upload_bytes, s.limits.uploads_per_frame};
    (void)s.plan_uploads(local);
    if (s.limits.uploads_per_frame - local.slots > cap.slots - left.slots) ++remaining.deferred;
  }
  s.grant = UploadBudget{cap.bytes - left.bytes, cap.slots - left.slots};
  remaining.bytes -= s.grant->bytes;
  remaining.slots -= s.grant->slots;
}

void ImagePool::flush(PaintList& list) {
  auto& s = *state_;
  const auto before = s.counters.uploads;
  for (const auto id : s.retired) list.invalidate_image(id);
  s.retired.clear();
  auto [left, slots, ignored] = std::exchange(s.grant, {}).value_or(
      UploadBudget{s.limits.upload_bytes, s.limits.uploads_per_frame});
  for (const auto& request : s.plan) {
    if (!detail::on_screen(request.priority)) break;
    auto it = s.cache.find(request.key);
    if (it == s.cache.end() || s.errors.contains(request.key)) continue;
    auto& entry = it->second;
    // Even after spending the last upload slot, already drawable tiles
    // later in the visible list will be painted. Never renew on layout,
    // stats, prefetch or a denied replay.
    if (entry.available(s.layout_frame)) {
      entry.paint_frame = s.layout_frame;
      continue;
    }
    if (!slots) continue;
    const auto bytes = entry.image.bitmap.pixels.size();
    if (bytes > left) { slots = 0; continue; }
    list.invalidate_image(entry.image.id);
    list.upload_image(entry.image);
    entry.uploaded = true;
    entry.paint_frame = s.layout_frame;
    ++s.counters.uploads;
    s.counters.upload_bytes += bytes;
    left -= bytes;
    --slots;
  }
  s.finish_uploads(s.counters.uploads != before);
}

std::size_t ImagePool::residency(std::span<ImageResidency> out) const {
  std::size_t n = 0;
  for (const auto& [key, entry] : state_->cache) {
    if (n == out.size()) break;
    out[n++] = {key, entry.image.id, entry.image.bitmap.pixels.capacity()};
  }
  return n;
}

std::optional<ImageAssetDescriptor> ImagePool::find(Key key) const {
  const auto it = state_->cache.find(key);
  if (it == state_->cache.end() || !it->second.available(state_->layout_frame) || state_->errors.contains(key)) return {};
  return describe_image_asset(it->second.image);
}

} // namespace cgpui::resources
