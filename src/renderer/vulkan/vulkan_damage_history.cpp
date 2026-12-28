#include "vulkan_damage_history_internal.hpp"

#include "vulkan_damage_rect_internal.hpp"
#include "vulkan_frame_draw_order_internal.hpp"

#include <algorithm>
#include <new>

namespace cgpui {

VkRect2D VulkanDamageFrame::difference(const VulkanDamageFrame& previous) const noexcept {
  if (!complete() || !previous.complete() ||
      extent_.width != previous.extent_.width || extent_.height != previous.extent_.height ||
      clear_.r != previous.clear_.r || clear_.g != previous.clear_.g ||
      clear_.b != previous.clear_.b || clear_.a != previous.clear_.a) return {};
  const auto same = [](const Draw& a, const Draw& b) {
    return a.kind == b.kind && a.bounds.offset.x == b.bounds.offset.x &&
           a.bounds.offset.y == b.bounds.offset.y && a.bounds.extent.width == b.bounds.extent.width &&
           a.bounds.extent.height == b.bounds.extent.height &&
           std::ranges::equal(a.vertices, b.vertices) && std::ranges::equal(a.indices, b.indices);
  };
  // Compare in paint order, not by buffer kind. Anchor the common suffix
  // before aligning the rest, so an insertion/deletion doesn't damage it.
  auto before = std::span(previous.draws_);
  auto after = std::span(draws_);
  while (!before.empty() && !after.empty() && same(before.back(), after.back())) {
    before = before.first(before.size() - 1);
    after = after.first(after.size() - 1);
  }
  VkRect2D region{};
  for (std::size_t i = 0; i < std::max(before.size(), after.size()); ++i) {
    if (i < before.size() && i < after.size() && same(before[i], after[i])) continue;
    if (i < before.size()) region = vulkan_cover_damage(region, before[i].bounds);
    if (i < after.size()) region = vulkan_cover_damage(region, after[i].bounds);
  }
  // Zero is the full-pass sentinel, not a zero-area render pass. Even an
  // identical scene must still complete acquisition, submission and capture.
  if (region.extent.width == extent_.width && region.extent.height == extent_.height) return {};
  return region;
}

void VulkanDamageHistory::reset(std::size_t image_count) {
  invalidate();
  images_.resize(image_count);
}

void VulkanDamageHistory::invalidate() noexcept {
  for (auto& image : images_) image.reset();
  pending_.reset();
  acquired_.reset();
}

void VulkanDamageHistory::begin(VkExtent2D extent, Color clear,
                                std::span<const VulkanFrameDrawOrderEntry> order) noexcept {
  if (images_.empty()) return;
  acquired_.reset();
  pending_.reset();
  try {
    pending_ = std::make_unique<VulkanDamageFrame>(extent, clear, order);
  } catch (const std::bad_alloc&) {
    // Optional optimization: acquire still retires any stale slot.
  }
}

VulkanDamageFrame* VulkanDamageHistory::candidate() const noexcept { return pending_.get(); }

VkRect2D VulkanDamageHistory::acquire(std::size_t image_index, bool retiring) noexcept {
  if (image_index >= images_.size() || acquired_) {
    invalidate();
    return {};
  }
  auto previous = std::move(images_[image_index]);
  if (retiring || !pending_ || !pending_->complete()) {
    pending_.reset();
    return {};
  }
  acquired_ = image_index;
  return previous ? pending_->difference(*previous) : VkRect2D{};
}

void VulkanDamageHistory::presented() noexcept {
  if (acquired_) images_[*acquired_] = std::move(pending_);
  acquired_.reset();
}

} // namespace cgpui
