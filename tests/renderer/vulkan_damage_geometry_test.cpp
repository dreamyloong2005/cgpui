#include "vulkan_damage_frame_internal.hpp"
#include "vulkan_damage_rect_internal.hpp"
#include "vulkan_frame_diagnostic_snapshot_internal.hpp"
#include "vulkan_solid_rect_geometry_internal.hpp"

#include <algorithm>
#include <array>
#include <cstdlib>
#include <iostream>
#include <limits>
#include <optional>

#define CHECK(...) do { if (!(__VA_ARGS__)) { std::cerr << __LINE__ << ": " #__VA_ARGS__ "\n"; return 1; } } while (false)

namespace {
using namespace cgpui;
using Kind = RendererPrimitiveKind;
using Entry = VulkanFrameDrawOrderEntry;
constexpr VkExtent2D extent{128, 96};
constexpr Entry solid{Kind::solid_rect, 0}, rounded{Kind::rounded_rect, 0}, shadow{Kind::box_shadow, 0};

bool area(VkRect2D rect, int x, int y, unsigned w, unsigned h) {
  return rect.offset.x == x && rect.offset.y == y && rect.extent.width == w && rect.extent.height == h;
}

void capture(VulkanDamageFrame& frame, RectGeometry solids = {}, RectGeometry corners = {},
             BoxShadowGeometry shadows = {}) {
  frame.capture(Kind::solid_rect, solids);
  frame.capture(Kind::rounded_rect, corners);
  frame.capture(shadows);
}

RectGeometry quad(SolidRect rect) {
  return vulkan_build_solid_rect_geometry(std::array{rect});
}
} // namespace

int main() {
  CHECK(area(vulkan_intersect_damage({{-8, -10}, {20, 12}}, {{2, 1}, {14, 20}}), 2, 1, 10, 1));
  CHECK(!vulkan_intersect_damage({{0, 0}, {7, 7}}, {{7, 2}, {1, 2}}).extent.width);
  CHECK(area(vulkan_intersect_damage({{1, 0}, {UINT32_MAX, 20}}, {{2, 1}, {2, 4}}), 2, 1, 2, 4));

  VulkanDamageFrame empty(extent, {}, {});
  capture(empty);
  CHECK(empty.complete());
  const std::array order{solid};
  const SolidRect box{.rect = {{4.5F, 12.75F}, {7, 3}},
                      .metadata = {.transform = AffineTransform::translation(12, 5)}};
  VulkanDamageFrame first(extent, {}, order), recolor(extent, {}, order), clipped(extent, {}, order);
  capture(first, quad(box));
  CHECK(first.complete() && area(first.difference(empty), 15, 16, 10, 6));
  auto changed = box;
  changed.color.r = 0.75F;
  capture(recolor, quad(changed));
  CHECK(area(recolor.difference(first), 15, 16, 10, 6));
  changed.clip_rect = Rect{{18.8F, 18}, {2, 1.2F}};
  capture(clipped, quad(changed));
  CHECK(area(clipped.difference(empty), 18, 18, 3, 2));
  CHECK(area(clipped.difference(recolor), 15, 16, 10, 6));
  VulkanDamageFrame topology(extent, {}, order);
  auto mesh = quad(box);
  mesh.indices[1] = 0;
  capture(topology, std::move(mesh));
  CHECK(area(first.difference(topology), 15, 16, 10, 6));

  // A full-screen suffix survives deletion and index rebasing.
  const SolidRect screen{.rect = {{0, 0}, {128, 96}}, .color = {0, 1, 0, 0.2F}};
  VulkanDamageFrame overlap(extent, {}, std::array{solid, Entry{Kind::solid_rect, 1}});
  VulkanDamageFrame suffix(extent, {}, order);
  capture(overlap, vulkan_build_solid_rect_geometry(std::array{box, screen}));
  capture(suffix, quad(screen));
  CHECK(area(suffix.difference(overlap), 15, 16, 10, 6));
  CHECK(!suffix.difference(empty).extent.width);
  const BoxShadowDraw drop{.rect = {{40, 35}, {30, 18}},
      .shadow = {.color = {.a = 0.8F}, .offset = {2, 3}, .blur_radius = 8, .spread_radius = 4}};
  VulkanDamageFrame blurred(extent, {}, std::array{shadow});
  capture(blurred, {}, {}, build_box_shadow_geometry(std::array{drop}));
  CHECK(area(empty.difference(blurred), 24, 20, 66, 54)); // 3 sigma + spread + AA and guard

  // Check the analytic bounds used by the timing log reader against
  // the actual uploaded shadow mesh for every pair of badge positions.
  std::array<std::optional<VulkanDamageFrame>, 60> badges;
  for (int i = 0; i < 60; ++i) {
    const BoxShadowDraw badge{.rect = {{320.25F + 4 * i, 236.5F}, {94, 58}}, .radius = BorderRadii::all(8),
        .shadow = {.color = {.a = 0.7F}, .offset = {2, 4}, .blur_radius = 12, .spread_radius = 2}};
    auto& f = badges[i].emplace(VkExtent2D{960, 540}, Color{}, std::array{shadow});
    capture(f, {}, {}, build_box_shadow_geometry(std::array{badge}));
    CHECK(f.complete());
  }
  for (int i = 0; i < 60; ++i) for (int j = 0; j < 60; ++j) {
    const auto rect = badges[i]->difference(*badges[j]);
    if (i == j) CHECK(!rect.extent.width);
    else CHECK(area(rect, 300 + 4 * std::min(i, j), 218, 139 + 4 * std::abs(i - j), 103));
  }

  const RoundedRectDraw corner{.rect = {{20, 14}, {12, 14}}, .radius = BorderRadii::all(2)};
  const auto corners = vulkan_build_rounded_rect_geometry(std::array{corner});
  VulkanDamageFrame a(extent, {}, std::array{solid, rounded}), b(extent, {}, std::array{rounded, solid});
  capture(a, quad(box), corners);
  capture(b, quad(box), corners);
  const auto reordered = b.difference(a);
  CHECK(reordered.extent.width && reordered.offset.x == 15 && reordered.offset.y <= 12);
  CHECK(reordered.extent.width >= 19 && reordered.extent.height >= 18);
  VulkanDamageFrame resized({127, 96}, {}, order);
  capture(resized, quad(box));
  CHECK(!resized.difference(empty).extent.width);

  VulkanDamageFrame malformed(extent, {}, order), oversized(extent, {}, order);
  auto invalid = quad(box);
  invalid.indices[0] = static_cast<std::uint32_t>(invalid.vertices.size());
  capture(malformed, std::move(invalid));
  CHECK(!malformed.complete());
  auto large = quad(box);
  large.vertices.reserve(2 * 1024 * 1024 / sizeof(RectVertex) + 1);
  capture(oversized, std::move(large));
  CHECK(!oversized.complete());

  // Recording and diagnostics both skip a draw when the two scissors miss.
  const auto geometry = quad(changed);
  const auto report = vulkan_build_frame_diagnostic_resources(
      extent, order, geometry.draws, {}, {}, {}, {}, {}, {}, {}, order, {{0, 0}, {5, 5}});
  CHECK(report.planned_draws.total_count == 1 && report.submitted_draws.total_count == 0);
  return 0;
}
