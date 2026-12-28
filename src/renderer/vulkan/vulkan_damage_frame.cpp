#include "vulkan_damage_frame_internal.hpp"

#include "vulkan_clip_scissor_internal.hpp"
#include "vulkan_damage_rect_internal.hpp"
#include "vulkan_frame_draw_order_internal.hpp"

#include <algorithm>
#include <cmath>

namespace cgpui {
namespace {

using Kind = RendererPrimitiveKind;
constexpr unsigned solid = 1, rounded = 2, shadow = 4;
constexpr float coordinate_limit = 1048576.0F;

// The uploaded mesh includes transforms, stroke, AA fringe and the complete
// analytic shadow quad. Allow an extra pixel for viewport/raster rounding.
template<class Vertex>
bool bounds(std::span<const Vertex> vertices, VkRect2D scissor, VkRect2D& result) {
  float left = coordinate_limit, top = coordinate_limit, right = -left, bottom = -top;
  for (const auto& vertex : vertices) {
    const auto [x, y] = vertex.position;
    if (!(std::abs(x) <= coordinate_limit && std::abs(y) <= coordinate_limit)) return false;
    left = std::min(left, x);
    top = std::min(top, y);
    right = std::max(right, x);
    bottom = std::max(bottom, y);
  }
  const auto x = static_cast<std::int32_t>(std::floor(left)) - 1;
  const auto y = static_cast<std::int32_t>(std::floor(top)) - 1;
  const auto width = static_cast<std::uint32_t>(static_cast<std::int32_t>(std::ceil(right)) + 1 - x);
  const auto height = static_cast<std::uint32_t>(static_cast<std::int32_t>(std::ceil(bottom)) + 1 - y);
  result = vulkan_intersect_damage({{x, y}, {width, height}}, scissor);
  return true;
}

} // namespace

VulkanDamageFrame::VulkanDamageFrame(VkExtent2D extent, Color clear,
                                     std::span<const VulkanFrameDrawOrderEntry> order)
    : extent_(extent), clear_(clear) {
  if (!extent.width || !extent.height || extent.width > 65536 || extent.height > 65536 ||
      order.size() > 4096) return;
  std::size_t solids = 0, rectangles = 0, shadows = 0;
  for (const auto& [kind, index] : order) {
    switch (kind) {
      case Kind::solid_rect: if (index != solids++) return; break;
      case Kind::rounded_rect: if (index != rectangles++) return; break;
      case Kind::box_shadow: if (index != shadows++) return; break;
      default: return;
    }
  }
  draws_.reserve(order.size());
  for (const auto& entry : order) draws_.push_back(Draw{.kind = entry.primitive_kind});
  valid_ = true;
}

template<class Geometry>
bool VulkanDamageFrame::collect(Kind kind, Geometry& geometry, Geometry& storage) noexcept {
  const auto take = [this](auto& source, auto& destination) {
    constexpr auto stride = sizeof(source[0]);
    if (source.capacity() > remaining_bytes_ / stride) return false;
    remaining_bytes_ -= source.capacity() * stride;
    destination = std::move(source);
    return true;
  };
  if (!take(geometry.vertices, storage.vertices) || !take(geometry.indices, storage.indices))
    return false;
  std::size_t source = 0, range = 0, index_end = 0;
  for (auto& draw : draws_) {
    if (draw.kind != kind) continue;
    const auto index = source++;
    if (range == geometry.draws.size() || geometry.draws[range].source_index > index) continue;
    const auto& item = geometry.draws[range++];
    if (item.source_index != index || !item.vertex_count || !item.index_count ||
        item.first_vertex > storage.vertices.size() ||
        item.vertex_count > storage.vertices.size() - item.first_vertex ||
        item.first_index < index_end || item.first_index > storage.indices.size() ||
        item.index_count > storage.indices.size() - item.first_index) return false;
    index_end = item.first_index + item.index_count;
    const auto vertices = std::span(std::as_const(storage.vertices)).subspan(item.first_vertex, item.vertex_count);
    const auto clip = vulkan_resolve_clip_stack_scissor(extent_, item.clip_rect, {});
    if (!bounds(vertices, clip.scissor, draw.bounds)) return false;
    draw.vertices = std::as_bytes(vertices);
    auto indices = std::span(storage.indices).subspan(item.first_index, item.index_count);
    // The upload already consumed the absolute indices. Compare local topology
    // so deleting a preceding primitive does not dirty an unchanged suffix.
    for (auto& value : indices) {
      if (value < item.first_vertex || value - item.first_vertex >= item.vertex_count) return false;
      value -= static_cast<std::uint32_t>(item.first_vertex);
    }
    draw.indices = indices;
  }
  return range == geometry.draws.size();
}

void VulkanDamageFrame::capture(Kind kind, RectGeometry& geometry) noexcept {
  const bool is_solid = kind == Kind::solid_rect;
  const auto bit = is_solid ? solid : rounded;
  valid_ = valid_ && (is_solid || kind == Kind::rounded_rect) && !(streams_ & bit) &&
           collect(kind, geometry, is_solid ? solids_ : rounded_);
  streams_ |= bit;
}

void VulkanDamageFrame::capture(BoxShadowGeometry& geometry) noexcept {
  valid_ = valid_ && !(streams_ & shadow) && collect(Kind::box_shadow, geometry, shadows_);
  streams_ |= shadow;
}

bool VulkanDamageFrame::complete() const noexcept {
  return valid_ && streams_ == (solid | rounded | shadow);
}

} // namespace cgpui
