#include "vulkan_damage_pixel_test_support.hpp"
#include "renderer_pixel_test_support.hpp"
#include "../support/frame_wait_test_support.hpp"

#include <cstdio>
#include <utility>

namespace cgpui_test {
namespace {
constexpr unsigned phase(unsigned step) { return step / 8; }
} // namespace

void paint_damage_scene(cgpui::RenderFrame& frame, unsigned step) {
  const auto block = phase(step);
  const float position = static_cast<float>(step % 8);
  frame.clear(block == 4 ? cgpui::Color{0, 0, 0.5F, 1} : cgpui::Color{1, 1, 1, 1});
  // A stable translucent draw spans even the resized target. A missing
  // scissor blends it twice over retained pixels outside the changed region.
  frame.draw_rect({.rect = {{0, 0}, {100, 90}}, .color = {0.2F, 0.5F, 0.8F, 0.4F}});
  if (block == 0 || block == 4) {
    frame.draw_rect({.rect = {{3.25F + position * 5, 6.5F}, {10, 9}},
                     .color = {1, 0, 0, 0.8F}});
  } else if (block == 1) {
    const cgpui::Rect box{{22, 20}, {16, 14}};
    const auto radius = cgpui::BorderRadii::all(position);
    frame.draw_box_shadow({.rect = box, .radius = radius,
        .shadow = {.color = {0, 0, 0, 0.85F}, .offset = {2, 3},
                   .blur_radius = 2 + position, .spread_radius = position * 0.5F}});
    frame.draw_rounded_rect({.rect = box, .color = {0.9F, 0.3F, 0, 1}, .radius = radius});
  } else if (block == 2) {
    const std::array clips{cgpui::Rect{{8, 10}, {42, 30}},
                           cgpui::Rect{{9 + position * 3, 8}, {14, 37}}};
    frame.draw_rect({.rect = {{4, 4}, {48, 48}}, .color = {0, 1, 0, 1},
        .clip_rect = cgpui::Rect{{5, 12}, {45, 26}},
        .clip_stack = cgpui::renderer_clip_stack_record(clips)});
  }
  // Block 3 removes the clipped draw, then holds that scene unchanged.
}

bool DamageStage::check(unsigned stage, unsigned step, bool enabled, DamagePass pass,
    cgpui::RendererFramePixels pixels, std::vector<cgpui::RendererFramePixels>& reference) {
  const auto area = pass.area;
  if (!pixels.valid() || pixels.width != (stage ? 96u : 64u) || pixels.height != (stage ? 80u : 64u) ||
      pass.extent.width != pixels.width || pass.extent.height != pixels.height ||
      pass.generation != stage + 1 || pass.clipped == enabled ||
      area.offset.x < 0 || area.offset.y < 0 || !area.extent.width || !area.extent.height ||
      std::uint64_t(area.offset.x) + area.extent.width > pixels.width ||
      std::uint64_t(area.offset.y) + area.extent.height > pixels.height) return false;
  const auto index = stage * damage_stage_frames + step;
  const auto rendered = std::uint64_t(area.extent.width) * area.extent.height;
  const auto full = std::uint64_t(pixels.width) * pixels.height;
  updated += rendered;
  total += full;
  if (!enabled) {
    if (rendered != full || reference.size() != index) return false;
    // A blank or stale reference must not allow an all-equal comparison.
    if (step && (pixels.rgba8 == reference.back().rgba8) != (step > 24 && step < 32)) return false;
    reference.push_back(std::move(pixels));
    return true;
  }

  const auto& expected = reference.at(index);
  if (pixels.encoding != expected.encoding || pixels.width != expected.width ||
      pixels.height != expected.height || pixels.rgba8 != expected.rgba8) return false;
  if (rendered < full) {
    // Compare against this image's last successful presentation, not step-1.
    const auto prior = previous.find(pass.image);
    if (prior == previous.end()) return false;
    const auto old_block = phase(prior->second % damage_stage_frames);
    if (phase(step) == 4 && old_block != 4) return false; // Clear color changed.
    if (!changes_inside(area, reference.at(prior->second), expected)) return false;
    // Movement, shadow growth and clipping must recur within their own
    // phase, not just the transition from a different primitive.
    if (old_block == phase(step) || phase(step) == 3) ++partials[phase(step)];
  }
  previous[pass.image] = index;
  return true;
}

bool DamageStage::finish(unsigned stage, bool enabled) const {
  std::printf("VULKAN_DAMAGE stage=%u enabled=%u unique_images=%zu area=%llu/%llu "
              "move=%u shadow=%u mask=%u deletion=%u after_clear=%u\n",
      stage, unsigned(enabled), previous.size(), static_cast<unsigned long long>(updated),
      static_cast<unsigned long long>(total), partials[0], partials[1], partials[2], partials[3], partials[4]);
  if (!enabled) return updated == total;
  for (const auto count : partials) if (!count) return false;
  return updated < total;
}

bool DamageStage::uncaptured(cgpui::Renderer& renderer, DamageTrace& trace, unsigned stage,
                             std::vector<cgpui::RendererFramePixels>& reference) {
  // Capture itself prevents command reuse. Exercise identical resource
  // signatures with moving damage without any readback, then check pixels.
  const auto start = stage * damage_stage_frames;
  const auto& retained = reference.at(start + damage_stage_frames - 1);
  unsigned regional = 0;
  for (unsigned step = 32; step < 38; ++step) {
    trace.begin_frame();
    auto frame = wait_for_test_frame(renderer);
    if (!frame || !*frame) return false;
    paint_damage_scene(**frame, step);
    if (!(*frame)->present()) return false;
    const auto pass = trace.completed_pass();
    const auto* old = renderer.last_frame_pixels();
    if (!pass || pass->generation != stage + 1 || pass->clipped ||
        !old || old->rgba8 != retained.rgba8) return false;
    const auto area = pass->area;
    if (area.extent.width < retained.width || area.extent.height < retained.height) {
      const auto prior = previous.find(pass->image);
      if (prior == previous.end() ||
          !changes_inside(area, reference.at(prior->second), reference.at(start + step))) return false;
      ++regional;
    }
    previous[pass->image] = start + step;
  }
  trace.begin_frame();
  auto frame = begin_pixel_capture(renderer);
  if (!frame || !regional) return false;
  paint_damage_scene(**frame, 38);
  if (!(*frame)->present()) return false;
  const auto pass = trace.completed_pass();
  auto captured = completed_pixel_capture(renderer);
  return pass && captured && check(stage, 38, true, *pass, std::move(*captured), reference);
}
} // namespace cgpui_test
