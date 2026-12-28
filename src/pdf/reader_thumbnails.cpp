#include "reader_internal.hpp"

#include <algorithm>
#include <array>

namespace cgpui::pdf {

void Reader::set_thumbnails(std::uint32_t first, std::uint32_t count) {
  state_->thumb_first = first;
  state_->thumb_count = std::min(count, detail::max_thumbnails);
}

std::optional<ImageAssetDescriptor> Reader::thumbnail(std::uint32_t page) const {
  const auto& s = *state_;
  const auto& strip = s.view.thumbnails;
  if (page < strip.first || page - strip.first >= strip.count) return {};
  return s.images.find(detail::thumbnail_raster(s.view.rotation).key(page));
}

std::size_t Reader::thumbnail_residency(std::span<resources::ImageResidency> out) const {
  std::array<resources::ImageResidency, detail::image_slots> slots;
  const auto n = state_->images.residency(slots);
  std::size_t used = 0;
  for (const auto& entry : std::span(slots).first(n)) {
    if (used == out.size()) break;
    if (entry.key & detail::thumbnail_bit) out[used++] = entry;
  }
  return used;
}

ThumbnailStatus Reader::thumbnail_status() const {
  const auto& s = *state_;
  auto strip = s.view.thumbnails;
  const auto preview = detail::thumbnail_raster(s.view.rotation);
  for (std::uint32_t i = 0; i < strip.count; ++i) {
    const auto key = preview.key(strip.first + i);
    if (s.images.find(key)) ++strip.ready;
    else if (!s.images.error(key).empty()) ++strip.failures;
  }
  std::array<resources::ImageResidency, detail::image_slots> slots;
  strip.entries = thumbnail_residency(slots);
  for (const auto& entry : std::span(slots).first(strip.entries)) strip.resident += entry.bytes;
  return strip;
}

} // namespace cgpui::pdf
