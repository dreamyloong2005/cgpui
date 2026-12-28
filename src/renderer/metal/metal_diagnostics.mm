#include "metal_renderer_internal.hpp"

#include <algorithm>

namespace cgpui {

void MetalRendererState::record_frame(
    RendererFrameTimings timings,
    const MetalFrameCommands& commands,
    std::span<const RendererCommandBatch> batches,
    std::size_t glyph_upload_byte_count,
    std::size_t image_upload_byte_count) {
  const std::size_t upload_byte_count =
      glyph_upload_byte_count + image_upload_byte_count;
  RendererDrawCounts draws;
  std::size_t submitted_batches = 0, culled_effects = 0, culled_images = 0;
  for (const auto& batch : batches) {
    const auto& key = batch.key;
    renderer_add_draw_count(draws, key.primitive_kind, batch.command_count);
    if (key.primitive_kind == RendererPrimitiveKind::effect) {
      // Each effect owns a separate batch and only visible effects get a pipeline.
      const auto& draw = commands.effects[batch.command_indices.front()];
      if (draw.pipeline == nil) {
        ++culled_effects;
        continue;
      }
    } else if (key.primitive_kind == RendererPrimitiveKind::image &&
               (key.clip_rect || key.clip_stack.current_clip_rect || !key.clip_stack.clips.empty()) &&
               !metal_resolve_clip(framebuffer_size, key.clip_rect, key.clip_stack).visible) {
      // All images in a batch share the same clip, regardless of source.
      culled_images += batch.command_count;
      continue;
    } else if (key.primitive_kind == RendererPrimitiveKind::image && !native.committed.empty()) {
      // A batch can mix pending providers, ordinary bitmaps and ready images.
      const auto skipped = std::ranges::count_if(batch.command_indices, [&](auto index) {
        const auto& pass = commands.image_draws[index].native_pass;
        return pass && metal_native_transparent(native.committed, pass);
      });
      culled_images += skipped;
      if (static_cast<std::size_t>(skipped) == batch.command_count) continue;
    }
    ++submitted_batches;
  }
  auto submitted_draws = draws;
  submitted_draws.effect_count -= culled_effects;
  submitted_draws.image_count -= culled_images;
  submitted_draws.total_count -= culled_effects + culled_images;
  // Even an entirely culled frame submits the clear (one batch, no draws).
  const RendererFrameWork planned{
      .batch_count = std::max<std::size_t>(1, batches.size()),
      .command_count = std::max<std::size_t>(1, draws.total_count),
      .upload_byte_count = upload_byte_count,
      .draw_count = draws.total_count};
  const RendererFrameWork submitted{
      .batch_count = std::max<std::size_t>(1, submitted_batches),
      .command_count = std::max<std::size_t>(1, submitted_draws.total_count),
      .upload_byte_count = upload_byte_count,
      .draw_count = submitted_draws.total_count};
  RendererUploadByteCounts uploads{
      .glyph_atlas_byte_count = glyph_upload_byte_count,
      .image_byte_count = image_upload_byte_count,
      .total_byte_count = upload_byte_count};
  const std::scoped_lock lock(snapshot_mutex);
  last_snapshot = RendererFrameDiagnosticSnapshot{
      .work = compare_renderer_frame_work(planned, submitted),
      .upload_bytes = uploads,
      .planned_draws = draws,
      .submitted_draws = submitted_draws,
      .timings = timings,
      // One offscreen scene pass plus one blur pass per backdrop.
      .backdrop_blur = {
          .blurred_backdrop_count = commands.backdrops.size(),
          .offscreen_pass_count =
              commands.backdrops.empty() ? 0 : commands.backdrops.size() + 1,
          .offscreen_targets_allocated = backdrop_scene != nil}};
  has_snapshot = true;
}

id<MTLBuffer> metal_encode_pixel_capture(
    MetalRendererState& state,
    id<MTLCommandBuffer> command_buffer,
    id<MTLTexture> texture,
    std::size_t& row_byte_count) {
  row_byte_count = ((texture.width * 4U + 255U) / 256U) * 256U;
  id<MTLBuffer> buffer = [state.device
      newBufferWithLength:row_byte_count * texture.height
                  options:MTLResourceStorageModeShared];
  if (buffer == nil) return nil;
  id<MTLBlitCommandEncoder> encoder = [command_buffer blitCommandEncoder];
  if (encoder == nil) return nil;
  [encoder copyFromTexture:texture
               sourceSlice:0
               sourceLevel:0
              sourceOrigin:MTLOriginMake(0, 0, 0)
                sourceSize:MTLSizeMake(texture.width, texture.height, 1)
                  toBuffer:buffer
         destinationOffset:0
    destinationBytesPerRow:row_byte_count
  destinationBytesPerImage:row_byte_count * texture.height];
  [encoder endEncoding];
  return buffer;
}

void MetalRendererState::store_pixels(
    id<MTLBuffer> buffer,
    std::uint32_t width,
    std::uint32_t height,
    std::size_t row_byte_count) {
  RendererFramePixels pixels{
      .width = width,
      .height = height,
      .encoding = RendererFramePixelEncoding::linear,
      .rgba8 = std::vector<std::uint8_t>(
          static_cast<std::size_t>(width) * height * 4U)};
  const auto* source = static_cast<const std::uint8_t*>(buffer.contents);
  for (std::uint32_t y = 0; y < height; ++y) {
    for (std::uint32_t x = 0; x < width; ++x) {
      const std::size_t source_index =
          static_cast<std::size_t>(y) * row_byte_count + x * 4U;
      const std::size_t destination_index =
          (static_cast<std::size_t>(y) * width + x) * 4U;
      pixels.rgba8[destination_index] = source[source_index + 2U];
      pixels.rgba8[destination_index + 1U] = source[source_index + 1U];
      pixels.rgba8[destination_index + 2U] = source[source_index];
      pixels.rgba8[destination_index + 3U] = source[source_index + 3U];
    }
  }
  const std::scoped_lock lock(snapshot_mutex);
  last_pixels = std::move(pixels);
  has_pixels = true;
}

const RendererFrameDiagnosticSnapshot* MetalRendererState::snapshot() const {
  const std::scoped_lock lock(snapshot_mutex);
  return has_snapshot ? &last_snapshot : nullptr;
}

const RendererFramePixels* MetalRendererState::pixels() const {
  const std::scoped_lock lock(snapshot_mutex);
  return has_pixels ? &last_pixels : nullptr;
}

}  // namespace cgpui
