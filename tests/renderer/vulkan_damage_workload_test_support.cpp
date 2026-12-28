#include "vulkan_damage_benchmark_test_support.hpp"
#include "vulkan_damage_overlay_test_support.hpp"

namespace cgpui_test {

// Both runs author the complete, identical scene. Moving the badge changes
// vertex data, not buffer sizes or the full-pass command signature.
void paint_damage_workload(cgpui::RenderFrame& frame, unsigned index, bool mixed) {
  using namespace cgpui;
  frame.clear({0.08F, 0.12F, 0.18F, 1});
  const auto card = BorderRadii::all(8);
  for (unsigned y = 0; y < 6; ++y) for (unsigned x = 0; x < 8; ++x) {
    const Rect box{{10.0F + x * 120, 9.0F + y * 90}, {100, 72}};
    const Rect clip{{x * 120.0F, y * 90.0F}, {120, 90}};
    frame.draw_box_shadow({.rect = box, .radius = card,
        .shadow = {.color = {0, 0, 0, 0.55F}, .offset = {2, 3}, .blur_radius = 6}, .clip_rect = clip});
    frame.draw_rounded_rect({.rect = box, .color = {0.22F, 0.28F, 0.35F, 1},
                             .radius = card, .clip_rect = clip});
    frame.draw_rect({.rect = {{box.origin.x + 6, box.origin.y + 12}, {72, 4}},
                     .color = {0.6F, 0.9F, 1, 0.65F}, .clip_rect = clip});
  }
  const auto step = index % damage_period;
  const Rect moving{{320.25F + step * 4, 236.5F}, {94, 58}};
  frame.draw_box_shadow({.rect = moving, .radius = card,
      .shadow = {.color = {0, 0, 0, 0.7F}, .offset = {2, 4}, .blur_radius = 12, .spread_radius = 2}});
  frame.draw_rounded_rect({.rect = moving, .color = {1, 0.55F, 0.04F, 0.93F}, .radius = card});
  // Catch repeated blending of a layer outside the damage.
  frame.draw_rect({.rect = {{0, 0}, {damage_width, damage_height}}, .color = {0.4F, 0.8F, 1, 0.1F}});
  if (mixed) paint_damage_overlay(frame, index);
}

} // namespace cgpui_test
