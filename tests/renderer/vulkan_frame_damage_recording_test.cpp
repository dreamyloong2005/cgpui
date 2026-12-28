#include "vulkan_frame_draw_recording_internal.hpp"

#include <array>
#include <cstdint>
#include <iostream>
#include <span>
#include <string>
#include <type_traits>
#include <utility>
#include <vector>

namespace {
using namespace cgpui;
using U = std::uint32_t;

// Only the Windows backend exposes replaceable imports. No loader or GPU.
template<class T>
struct Hook {
  T& slot;
  T original;
  Hook(T& target, T replacement) : slot(target), original(std::exchange(target, replacement)) {}
  ~Hook() { slot = original; }
};

template<class T>
T handle(std::uintptr_t id) {
  if constexpr (std::is_pointer_v<T>) return reinterpret_cast<T>(id);
  else return static_cast<T>(id);
}

struct Draw {
  U first;
  int x, y;
  U width, height;
  bool operator==(const Draw&) const = default;
};
struct Trace {
  std::string calls;
  std::vector<Draw> draws;
  VkBuffer vertex{};
  VkRect2D area{};
} trace;

VKAPI_ATTR void VKAPI_CALL pipeline(VkCommandBuffer, VkPipelineBindPoint, VkPipeline value) {
  trace.calls += value == handle<VkPipeline>(1) ? 'P' : value == handle<VkPipeline>(2) ? 'B' : '?';
}
VKAPI_ATTR void VKAPI_CALL viewport(VkCommandBuffer, U first, U count, const VkViewport* v) {
  trace.calls += !first && count == 1 && v->x == 0 && v->y == 0 && v->width == 64 && v->height == 48 ? 'v' : '?';
}
VKAPI_ATTR void VKAPI_CALL vertices(VkCommandBuffer, U, U, const VkBuffer* buffers, const VkDeviceSize*) {
  trace.vertex = *buffers;
  trace.calls += *buffers == handle<VkBuffer>(1) ? 'S' : *buffers == handle<VkBuffer>(2) ? 'R' :
                 *buffers == handle<VkBuffer>(3) ? 'H' : '?';
}
VKAPI_ATTR void VKAPI_CALL indices(VkCommandBuffer, VkBuffer value, VkDeviceSize offset, VkIndexType type) {
  trace.calls += value == trace.vertex && !offset && type == VK_INDEX_TYPE_UINT32 ? 'i' : '?';
}
VKAPI_ATTR void VKAPI_CALL push(VkCommandBuffer, VkPipelineLayout, VkShaderStageFlags, U, U, const void*) {
  trace.calls += 'p';
}
VKAPI_ATTR void VKAPI_CALL scissor(VkCommandBuffer, U first, U count, const VkRect2D* area) {
  trace.area = *area;
  trace.calls += !first && count == 1 ? 's' : '?';
}
VKAPI_ATTR void VKAPI_CALL draw(VkCommandBuffer, U count, U instances, U first, std::int32_t base, U start) {
  const auto [p, size] = trace.area;
  trace.draws.push_back({first, p.x, p.y, size.width, size.height});
  trace.calls += count == 6 && instances == 1 && !base && !start ? 'd' : '?';
}

VulkanRoundedRectBufferResources geometry(unsigned id, std::vector<VulkanRoundedRectDrawRange> ranges) {
  VulkanRoundedRectBufferResources buffers;
  buffers.vertices.buffer = buffers.indices.buffer = handle<VkBuffer>(id);
  buffers.draws = std::move(ranges);
  return buffers;
}
} // namespace

int main() {
  Hook p{cgpui::vkCmdBindPipeline, pipeline};
  Hook v{cgpui::vkCmdSetViewport, viewport};
  Hook vb{cgpui::vkCmdBindVertexBuffers, vertices};
  Hook ib{cgpui::vkCmdBindIndexBuffer, indices};
  Hook pc{cgpui::vkCmdPushConstants, push};
  Hook s{cgpui::vkCmdSetScissor, scissor};
  Hook d{cgpui::vkCmdDrawIndexed, draw};

  using Entry = VulkanFrameDrawOrderEntry;
  using Kind = RendererPrimitiveKind;
  const std::array order{Entry{Kind::solid_rect, 0}, Entry{Kind::solid_rect, 1},
      Entry{Kind::box_shadow, 0}, Entry{Kind::solid_rect, 2}, Entry{Kind::rounded_rect, 0},
      Entry{Kind::box_shadow, 1}, Entry{Kind::rounded_rect, 1}, Entry{Kind::solid_rect, 3}};
  const Rect edge{{0, 0}, {10, 10}}, fractional{{8.5F, 11.75F}, {7, 6.5F}};
  const auto solid = geometry(1, {{0, 0, 4, 0, 6, edge}, {1, 4, 4, 6, 6, fractional},
                                  {2, 8, 4, 12, 6, {}}, {3, 12, 4, 18, 6, {}}});
  const auto rounded = geometry(2, {{0, 0, 4, 0, 6, {}}, {1, 4, 4, 6, 6, edge}});
  const auto shadow = geometry(3, {{0, 0, 4, 0, 6, edge}, {1, 4, 4, 6, 6, {}}});
  const VulkanRoundedRectPipelineResources shapes{.pipeline = handle<VkPipeline>(1)};
  const VulkanRoundedRectPipelineResources shadows{.pipeline = handle<VkPipeline>(2)};
  const auto record = [&](VkRect2D damage, std::size_t count) {
    trace = {};
    vulkan_record_frame_draws(handle<VkCommandBuffer>(1), {64, 48}, shapes, solid, rounded,
        {}, {}, {}, {}, {}, {}, std::span(order).first(count), {&shadows, &shadow}, nullptr, damage);
  };
  const VkRect2D damage{{10, 10}, {12, 10}};
  record(damage, 1);
  if (!trace.calls.empty()) {
    std::cerr << "edge contact must emit no commands: " << trace.calls << '\n';
    return 1;
  }

  // P/B pipeline, S/R/H vertex stream, viewport/index/push, scissor/draw.
  // Skipping a leading solid or an intervening shadow/rounded draw must
  // neither consume the first bind nor disturb the previous visible state.
  record(damage, order.size());
  if (trace.calls != "PvSipsdsd" "vRipsd" "BvHipsd" "PvSipsd" ||
      trace.draws != std::vector<Draw>{{6, 10, 11, 6, 8}, {12, 10, 10, 12, 10},
          {0, 10, 10, 12, 10}, {6, 10, 10, 12, 10}, {18, 10, 10, 12, 10}}) {
    std::cerr << "partial: " << trace.calls << '\n';
    return 2;
  }
  record({}, order.size());
  if (trace.calls != "PvSipsdsd" "BvHipsd" "PvSipsd" "vRipsd" "BvHipsd" "PvRipsd" "vSipsd" ||
      trace.draws != std::vector<Draw>{{0, 0, 0, 10, 10}, {6, 8, 11, 8, 8}, {0, 0, 0, 10, 10},
          {12, 0, 0, 64, 48}, {0, 0, 0, 64, 48}, {6, 0, 0, 64, 48}, {6, 0, 0, 10, 10},
          {18, 0, 0, 64, 48}}) {
    std::cerr << "full: " << trace.calls << '\n';
    return 3;
  }
  return 0;
}
