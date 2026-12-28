#pragma once

#include "cgpui/renderer/planning/box_shadow_geometry.hpp"
#include "vulkan_platform_internal.hpp"

#include <cstddef>
#include <span>
#include <vector>

namespace cgpui {

struct VulkanFrameDrawOrderEntry;

// One immutable snapshot after preparation. Draw views refer only to this
// frame's own vectors, never to a mapped GPU buffer or to authored commands.
class VulkanDamageFrame {
 public:
  VulkanDamageFrame(VkExtent2D extent, Color clear, std::span<const VulkanFrameDrawOrderEntry> order);
  VulkanDamageFrame(const VulkanDamageFrame&) = delete;
  VulkanDamageFrame& operator=(const VulkanDamageFrame&) = delete;

  // Called after both uploads. Take the disposable CPU arrays, not the draw
  // ranges (those are still needed by recording and diagnostics).
  void capture(RendererPrimitiveKind kind, RectGeometry& geometry) noexcept;
  void capture(BoxShadowGeometry& geometry) noexcept;
  [[nodiscard]] bool complete() const noexcept;
  [[nodiscard]] VkRect2D difference(const VulkanDamageFrame& previous) const noexcept;

 private:
  struct Draw {
    RendererPrimitiveKind kind;
    VkRect2D bounds{};
    std::span<const std::byte> vertices;
    std::span<const std::uint32_t> indices;
  };

  template<class Geometry>
  bool collect(RendererPrimitiveKind kind, Geometry& geometry, Geometry& storage) noexcept;
  VkExtent2D extent_;
  Color clear_;
  std::vector<Draw> draws_;
  RectGeometry solids_, rounded_;
  BoxShadowGeometry shadows_;
  std::size_t remaining_bytes_ = 2 * 1024 * 1024;
  unsigned streams_ = 0;
  bool valid_ = false;
};

} // namespace cgpui
