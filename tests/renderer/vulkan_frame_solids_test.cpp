#include "vulkan_frame_batches_internal.hpp"
#include "vulkan_frame_diagnostic_snapshot_internal.hpp"
#include "vulkan_frame_solids_internal.hpp"
#include "vulkan_solid_rect_geometry_internal.hpp"

#include <algorithm>
#include <array>
#include <iostream>

#define CHECK(...) do { if (!(__VA_ARGS__)) { std::cerr << __LINE__ << ": " #__VA_ARGS__ "\n"; return 1; } } while (false)

int main() {
  using namespace cgpui;
  using Kind = RendererPrimitiveKind;
  using Entry = VulkanFrameDrawOrderEntry;
  const std::array<SolidRect, 2> rects{{
      {.rect = {{0, 0}, {30, 50}}},
      {.rect = {{40, 60}, {10, 4}}},
  }};
  const std::array<Entry, 3> plain{{{Kind::solid_rect, 0}, {Kind::text, 0}, {Kind::solid_rect, 1}}};
  const VulkanFrameSolids borrowed(plain, rects, {}, {});
  CHECK(borrowed.rects.data() == rects.data() && borrowed.rects.size() == rects.size());
  CHECK(borrowed.order.data() == plain.data() && borrowed.order.size() == plain.size());

  const auto clips = renderer_clip_stack_record(std::array{Rect{{5, 4}, {8, 20}}});
  const auto composition = renderer_composition_stack_record(std::array{PaintMetadata{.opacity = 0.5F}});
  const std::array<TextSelectionDraw, 2> selections{{
      {.rect = {{2, 3}, {20, 12}}, .color = {0, 1, 0, 0.5F},
       .clip_rect = Rect{{2, 2}, {8, 10}}, .clip_stack = clips,
       .composition_stack = composition, .metadata = {.opacity = 0.75F}},
      {.rect = {{8, 3}, {0, 12}}}, // No surviving width, but still consumes a source slot.
  }};
  const std::array<TextCaretDraw, 2> carets{{
      {.rect = {{14, 3}, {1, 12}}, .color = {1, 0, 0, 1},
       .clip_rect = Rect{{14, 4}, {1, 8}}, .metadata = {.opacity = 0.25F}},
      {.rect = {{42, 60}, {1, 4}}, .color = {0, 0, 1, 1}},
  }};
  const std::array<Entry, 7> authored{{
      {Kind::solid_rect, 0}, {Kind::text_selection, 0}, {Kind::backdrop_blur, 0},
      {Kind::text_selection, 1}, {Kind::text_caret, 0}, {Kind::solid_rect, 1}, {Kind::text_caret, 1},
  }};
  const VulkanFrameSolids frame(authored, rects, selections, carets);
  const std::array<Entry, 7> physical{{
      {Kind::solid_rect, 0}, {Kind::solid_rect, 1}, {Kind::backdrop_blur, 0},
      {Kind::solid_rect, 2}, {Kind::solid_rect, 3}, {Kind::solid_rect, 4}, {Kind::solid_rect, 5},
  }};
  CHECK(std::ranges::equal(frame.order, physical) && frame.rects.size() == 6);
  const auto& highlight = frame.rects[1];
  CHECK(highlight.clip_stack == clips && highlight.composition_stack == composition);
  CHECK(highlight.metadata == selections[0].metadata && highlight.color.g == 1);
  CHECK(frame.rects[3].metadata == carets[0].metadata && frame.rects[3].color.r == 1);
  CHECK(frame.rects[4].rect.origin.x == 40 && frame.rects[5].color.b == 1);

  const auto geometry = vulkan_build_solid_rect_geometry(frame.rects);
  const auto& draws = geometry.draws;
  CHECK(draws.size() == 5 && draws[1].source_index == 1 && draws[2].source_index == 3);
  CHECK(draws[1].clip_rect && draws[1].clip_rect->origin.x == 5 && draws[1].clip_rect->size.width == 5);
  CHECK(draws[2].clip_rect && draws[2].clip_rect->origin.y == 4 && draws[2].clip_rect->size.height == 8);
  CHECK(geometry.vertices.at(draws[1].first_vertex).color[3] == 0.25F);
  CHECK(geometry.vertices.at(draws[2].first_vertex).color[3] == 0.25F);
  // Each backdrop segment restarts the cursor, not the shared buffer's source indices.
  VulkanFrameDrawOrderCursor before(frame.order.first(2), draws, {}, {});
  VulkanFrameDrawOrderCursor after(frame.order.subspan(3), draws, {}, {});
  using Resource = VulkanFrameDrawResourceKind;
  for (std::size_t i = 0; i < 2; ++i)
    CHECK(before.next() == VulkanResolvedFrameDraw{Resource::solid_rect, i});
  CHECK(!before.next());
  for (std::size_t i = 2; i < 5; ++i)
    CHECK(after.next() == VulkanResolvedFrameDraw{Resource::solid_rect, i});
  CHECK(!after.next());

  const std::array<BackdropBlurDraw, 1> blur{};
  const std::array<VulkanBackdropBlurPass, 1> passes{{{.source_index = 0}}};
  const auto batches = vulkan_build_frame_batches(authored, {
      .rects = rects, .backdrops = blur, .selections = selections, .carets = carets});
  CHECK(batches.size() == authored.size() && batches[1].key.primitive_kind == Kind::text_selection);
  const auto report = vulkan_build_frame_diagnostic_resources(
      {64, 64}, authored, draws, {}, {}, {}, batches, {}, passes, {}, frame.order);
  CHECK(report.planned_draws.total_count == 7 && report.submitted_draws.total_count == 6);
  CHECK(report.submitted_command_count == 6 && report.submitted_batch_count == 6);
  CHECK(report.submitted_draws.text_selection_count == 1 && report.submitted_draws.text_caret_count == 2);
  CHECK(report.submitted_resources.at(1) == RendererFrameResource{Kind::text_selection, 0, 1});
  CHECK(report.submitted_resources.at(3) == RendererFrameResource{Kind::text_caret, 0, 3});
  CHECK(report.submitted_resources.at(4) == RendererFrameResource{Kind::solid_rect, 1, 4});
  CHECK(report.submitted_resources.at(5) == RendererFrameResource{Kind::text_caret, 1, 5});
  CHECK(report.dropped_resources.resources.size() == 1);
  CHECK(report.dropped_resources.resources.front().resource == RendererFrameResource{Kind::text_selection, 1, 2});
  CHECK(report.dropped_resources.missing_submission_resource_count == 1);
  CHECK(!report.dropped_resources.unsupported_primitive_count);

  // These quads have geometry but recording skips empty scissors. A partial
  // scissor survives; two fully clipped selections share one dropped batch.
  const std::array<Entry, 5> clipped_order{{
      {Kind::text_selection, 0}, {Kind::text_selection, 1}, {Kind::text_caret, 0},
      {Kind::text_caret, 1}, {Kind::text, 0}}};
  const Rect box{{0, 0}, {20, 20}}, empty{{1, 1}, {0, 5}}, outside{{32, 1}, {1, 1}};
  const std::array<TextSelectionDraw, 2> highlights{{
      {.rect = box, .clip_rect = empty}, {.rect = box, .clip_rect = empty}}};
  const std::array<TextCaretDraw, 2> bars{{
      {.rect = box, .clip_rect = outside}, {.rect = box, .clip_rect = Rect{{15, 1}, {2, 2}}}}};
  const std::array<TextDraw, 1> text{};
  const std::array<VulkanGlyphAtlasDrawBinding, 2> bindings{{
      {.text_draw_index = 0, .clip_rect = outside}, {.text_draw_index = 0}}};
  const auto clipped_batches = vulkan_build_frame_batches(clipped_order, {
      .text = text, .selections = highlights, .carets = bars});
  const VulkanFrameSolids clipped(clipped_order, {}, highlights, bars);
  const auto quads = vulkan_build_solid_rect_geometry(clipped.rects);
  CHECK(quads.draws.size() == 4 && clipped_batches.size() == 4);
  const auto visible = vulkan_build_frame_diagnostic_resources(
      {16, 16}, clipped_order, quads.draws, {}, bindings, {}, clipped_batches, {}, {}, {}, clipped.order);
  CHECK(visible.planned_draws.total_count == 6 && visible.submitted_draws.total_count == 2);
  CHECK(visible.submitted_command_count == 2 && visible.submitted_batch_count == 2);
  CHECK(visible.submitted_resources.at(0) == RendererFrameResource{Kind::text_caret, 1, 3});
  CHECK(visible.submitted_resources.at(1) == RendererFrameResource{Kind::text, 0, 1});
  CHECK(visible.dropped_resources.counts.text_selection_count == 2);
  CHECK(visible.dropped_resources.counts.text_caret_count == 1);
  CHECK(visible.dropped_resources.counts.text_count == 1);
  return 0;
}
