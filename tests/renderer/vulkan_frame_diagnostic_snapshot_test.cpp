#include "cgpui/renderer/renderer.hpp"
#include "vulkan_frame_batches_internal.hpp"
#include "vulkan_frame_diagnostic_snapshot_internal.hpp"

#include <array>
#include <cstdlib>
#include <fstream>
#include <iterator>
#include <limits>
#include <string>
#include <vector>

namespace {

class DefaultDiagnosticRenderer final : public cgpui::Renderer {
 public:
  cgpui::Result<void> resize(cgpui::Size, cgpui::DpiScale) override {
    return {};
  }

  cgpui::Result<std::unique_ptr<cgpui::RenderFrame>> begin_frame() override {
    return std::unique_ptr<cgpui::RenderFrame>{};
  }
};

std::string source_root() {
  if (const char* root = CGPUI_SOURCE_ROOT; root != nullptr) {
    return root;
  }
  return ".";
}

std::string read_source(const char* path) {
  std::ifstream source(source_root() + "/" + path);
  if (!source) {
    source.open(path);
  }
  return source ? std::string{
                      std::istreambuf_iterator<char>(source),
                      std::istreambuf_iterator<char>()}
                : std::string{};
}

bool contains(const std::string& text, const char* value) {
  return text.find(value) != std::string::npos;
}

std::vector<cgpui::RendererCommandBatch> command_batches() {
  using Kind = cgpui::RendererPrimitiveKind;
  return {
      {.key = {.primitive_kind = Kind::solid_rect}, .command_indices = {0}},
      {.key = {.primitive_kind = Kind::rounded_rect}, .command_indices = {0}},
      {.key = {.primitive_kind = Kind::text}, .command_indices = {0}},
      {.key = {.primitive_kind = Kind::text_selection}, .command_indices = {0}},
      {.key = {.primitive_kind = Kind::text_caret}, .command_indices = {0}},
      {.key = {.primitive_kind = Kind::image}, .command_indices = {0}},
  };
}

int test_builds_live_resource_accounting() {
  using Kind = cgpui::RendererPrimitiveKind;
  const std::array draw_order{
      cgpui::VulkanFrameDrawOrderEntry{.primitive_kind = Kind::solid_rect},
      cgpui::VulkanFrameDrawOrderEntry{.primitive_kind = Kind::rounded_rect},
      cgpui::VulkanFrameDrawOrderEntry{.primitive_kind = Kind::text},
      cgpui::VulkanFrameDrawOrderEntry{.primitive_kind = Kind::text_selection},
      cgpui::VulkanFrameDrawOrderEntry{.primitive_kind = Kind::text_caret},
      cgpui::VulkanFrameDrawOrderEntry{.primitive_kind = Kind::image},
  };
  const std::array solid_draws{
      cgpui::VulkanRoundedRectDrawRange{.source_index = 0}};
  const std::array rounded_draws{
      cgpui::VulkanRoundedRectDrawRange{.source_index = 0}};
  const std::array text_bindings{
      cgpui::VulkanGlyphAtlasDrawBinding{.text_draw_index = 0},
      cgpui::VulkanGlyphAtlasDrawBinding{.text_draw_index = 0},
  };
  const std::array submitted_image_indices{std::size_t{0}};
  const std::vector batches = command_batches();
  const cgpui::VulkanFrameDiagnosticResources resources =
      cgpui::vulkan_build_frame_diagnostic_resources(
          {64, 64}, draw_order,
          solid_draws,
          rounded_draws,
          text_bindings,
          submitted_image_indices,
          batches);
  return resources.planned_resources.size() == 7 &&
                 resources.submitted_resources.size() == 5 &&
                 resources.planned_draws.total_count == 7 &&
                 resources.submitted_draws.total_count == 5 &&
                 resources.submitted_command_count == 4 &&
                 resources.submitted_batch_count == 4 &&
                 resources.dropped_resources.resources.size() == 2 &&
                 resources.dropped_resources.counts.text_selection_count == 1 &&
                 resources.dropped_resources.counts.text_caret_count == 1
             ? 0
             : 10;
}

int test_effect_batch_boundaries() {
  using namespace cgpui;
  using Kind = RendererPrimitiveKind;
  const std::array<VulkanFrameDrawOrderEntry, 4> order{{
      {Kind::solid_rect, 0}, {Kind::effect, 0}, {Kind::effect, 1}, {Kind::solid_rect, 1}}};
  const std::array<SolidRect, 2> rects{};
  const std::array<EffectDraw, 2> draws{};
  const auto batches = vulkan_build_frame_batches(order, {.rects = rects, .effects = draws});
  if (batches.size() != order.size()) return 11;
  for (std::size_t i = 0; i < order.size(); ++i)
    if (batches[i].key.primitive_kind != order[i].primitive_kind ||
        batches[i].command_indices != std::vector{order[i].command_index}) return 13;
  const std::array<VulkanRoundedRectDrawRange, 2> solids{{{.source_index = 0}, {.source_index = 1}}};
  // The first effect was fully clipped. Count the second exactly once.
  const std::array effects{VulkanRoundedRectDrawRange{.source_index = 1}};
  const auto resources = vulkan_build_frame_diagnostic_resources(
      {64, 64}, order, solids, {}, {}, {}, batches, {}, {}, effects);
  return resources.planned_draws.effect_count == 2 && resources.submitted_draws.effect_count == 1 &&
      resources.submitted_command_count == 3 && resources.submitted_batch_count == 3 ? 0 : 12;
}

int test_builds_frame_snapshot() {
  using Kind = cgpui::RendererPrimitiveKind;
  const std::array draw_order{
      cgpui::VulkanFrameDrawOrderEntry{.primitive_kind = Kind::solid_rect},
      cgpui::VulkanFrameDrawOrderEntry{.primitive_kind = Kind::text_selection},
  };
  const std::array solid_draws{
      cgpui::VulkanRoundedRectDrawRange{.source_index = 0}};
  const std::vector batches{
      cgpui::RendererCommandBatch{
          .key = {.primitive_kind = Kind::solid_rect},
          .command_indices = {0},
      },
      cgpui::RendererCommandBatch{
          .key = {.primitive_kind = Kind::text_selection},
          .command_indices = {0},
      },
  };
  const cgpui::VulkanFrameDiagnosticResources resources =
      cgpui::vulkan_build_frame_diagnostic_resources(
          {64, 64}, draw_order, solid_draws, {}, {}, {}, batches);
  const cgpui::RendererFrameDiagnosticSnapshot snapshot =
      cgpui::vulkan_build_frame_diagnostic_snapshot(
          draw_order.size(),
          batches.size(),
          resources,
          cgpui::RendererUploadByteCounts{
              .glyph_atlas_byte_count = 3,
              .image_byte_count = 5,
              .total_byte_count = 8,
          },
          cgpui::RendererFrameTimings{.total_nanoseconds = 13});
  return snapshot.work.planned_work.command_count == 2 &&
                 snapshot.work.submitted_work.command_count == 1 &&
                 snapshot.work.pending_command_count == 1 &&
                 snapshot.work.pending_batch_count == 1 &&
                 snapshot.work.pending_draw_count == 1 &&
                 snapshot.upload_bytes.total_byte_count == 8 &&
                 !snapshot.retained_image_byte_count && !snapshot.retained_image_byte_count_saturated &&
                 snapshot.timings.total_nanoseconds == 13 &&
                 snapshot.dropped_resources.resources.size() == 1
             ? 0
             : 20;
}

int test_dirty_glyph_and_image_bytes() {
  using namespace cgpui;
  const RendererUploadByteCounts images{.image_byte_count = 5, .total_byte_count = 5};
  const auto reused = vulkan_merge_upload_byte_counts({}, images);
  if (reused.glyph_atlas_byte_count || reused.total_byte_count != 5 || reused.saturated) return 21;
  std::array commands{
      GlyphAtlasProductionUploadCommand{.byte_offset = 40, .byte_size = 3},
      GlyphAtlasProductionUploadCommand{.page_index = 1, .byte_size = 7}};
  const auto added = vulkan_merge_upload_byte_counts(commands, images);
  if (added.glyph_atlas_byte_count != 10 || added.image_byte_count != 5 ||
      added.total_byte_count != 15 || added.saturated) return 22;
  constexpr auto max_bytes = std::numeric_limits<std::size_t>::max();
  commands[1].byte_size = max_bytes;
  const auto saturated = vulkan_merge_upload_byte_counts(commands, {});
  if (!saturated.saturated || saturated.glyph_atlas_byte_count != max_bytes) return 23;
  commands[1].byte_size = max_bytes - 3;
  const auto sum = vulkan_merge_upload_byte_counts(commands, images);
  return sum.saturated && sum.total_byte_count == max_bytes ? 0 : 24;
}

int test_default_renderer_has_no_snapshot() {
  const DefaultDiagnosticRenderer renderer;
  return renderer.last_frame_diagnostic_snapshot() == nullptr ? 0 : 30;
}

int test_structure() {
  const std::string public_header = read_source(
      "include/cgpui/renderer/renderer_frame_diagnostic_snapshot.hpp");
  const std::string private_header = read_source(
      "src/renderer/vulkan/vulkan_frame_diagnostic_snapshot_internal.hpp");
  const std::string resources = read_source(
      "src/renderer/vulkan/vulkan_frame_diagnostic_resources.cpp");
  const std::string timing = read_source(
      "src/renderer/vulkan/vulkan_frame_diagnostic_timing.cpp");
  const std::string presentation =
      read_source("src/renderer/vulkan/vulkan_presentation.cpp");
  const std::string lifetime =
      read_source("tests/renderer/vulkan_frame_lifetime_test.cpp");
  if (!contains(public_header, "struct RendererFrameDiagnosticSnapshot") ||
      !contains(private_header, "struct VulkanFrameDiagnosticResources") ||
      !contains(resources, "vulkan_build_frame_diagnostic_resources(") ||
      !contains(timing, "VulkanFrameDiagnosticTimer::finish_stage(") ||
      !contains(presentation, "last_frame_diagnostic_snapshot_") ||
      !contains(lifetime, "last_frame_diagnostic_snapshot()")) {
    return 50;
  }

  return 0;
}

} // namespace

int main() {
  if (const int result = test_effect_batch_boundaries(); result != 0) return result;
  if (const int result = test_dirty_glyph_and_image_bytes(); result != 0) {
    return result;
  }
  if (const int result = test_builds_live_resource_accounting(); result != 0) {
    return result;
  }
  if (const int result = test_builds_frame_snapshot(); result != 0) {
    return result;
  }
  if (const int result = test_default_renderer_has_no_snapshot(); result != 0) {
    return result;
  }
  return test_structure();
}
