#pragma once

#include "cgpui/renderer/effect_draw.hpp"
#include "vulkan_frame_draw_order_internal.hpp"

#include <span>
#include <vector>

namespace cgpui {

// Borrowed from the same frame as the order entries, indexed per primitive.
struct VulkanFrameBatchSources {
  std::span<const SolidRect> rects;
  std::span<const RoundedRectDraw> rounded;
  std::span<const EffectDraw> effects;
  std::span<const BoxShadowDraw> shadows;
  std::span<const BackdropBlurDraw> backdrops;
  std::span<const TextDraw> text;
  std::span<const TextSelectionDraw> selections;
  std::span<const TextCaretDraw> carets;
  std::span<const ImageDraw> images;
};

[[nodiscard]] std::vector<RendererCommandBatch> vulkan_build_frame_batches(
    std::span<const VulkanFrameDrawOrderEntry> order, const VulkanFrameBatchSources& sources);

} // namespace cgpui
