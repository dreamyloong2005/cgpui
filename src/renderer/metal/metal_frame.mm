#include "metal_effects_internal.hpp"
#include "metal_external_internal.hpp"
#include "metal_offscreen_frame_internal.hpp"

#include "../renderer_device_pixels_internal.hpp"

#include <algorithm>
#include <chrono>

namespace cgpui {
namespace {

using Clock = std::chrono::steady_clock;

std::uint64_t elapsed_nanoseconds(Clock::time_point started) {
  return static_cast<std::uint64_t>(
      std::chrono::duration_cast<std::chrono::nanoseconds>(
          Clock::now() - started).count());
}

class MetalFrame final : public RenderFrame {
 public:
  MetalFrame(
      std::shared_ptr<MetalRendererState> state,
      MetalAcquiredFrame resources)
      : state_(std::move(state)), resources_(std::move(resources)) {}

  ~MetalFrame() override {
    if (resources_.pacing_slot) state_->pacing.release();
  }

  void clear(Color color) override { clear_color_ = color; }
  void draw_rect(const SolidRect& rect) override {
    commands_.draw_order.push_back({
        .primitive_kind = RendererPrimitiveKind::solid_rect,
        .command_index = commands_.solid_rects.size()});
    commands_.solid_rects.push_back(
        renderer_to_device_pixels(rect, state_->scale));
  }
  void draw_effect(const EffectDraw& effect) override {
    if (!effect.program) return RenderFrame::draw_effect(effect);
    commands_.draw_order.push_back({
        .primitive_kind = RendererPrimitiveKind::effect,
        .command_index = commands_.effects.size()});
    commands_.effects.push_back({.draw = effect});
  }
  void draw_rounded_rect(const RoundedRectDraw& rect) override {
    commands_.draw_order.push_back({
        .primitive_kind = RendererPrimitiveKind::rounded_rect,
        .command_index = commands_.rounded_rects.size()});
    commands_.rounded_rects.push_back(
        renderer_to_device_pixels(rect, state_->scale));
  }
  void draw_box_shadow(const BoxShadowDraw& shadow) override {
    commands_.draw_order.push_back({
        .primitive_kind = RendererPrimitiveKind::box_shadow,
        .command_index = commands_.box_shadows.size()});
    commands_.box_shadows.push_back(
        renderer_to_device_pixels(shadow, state_->scale));
  }
  void draw_backdrop_blur(const BackdropBlurDraw& backdrop) override {
    commands_.draw_order.push_back({
        .primitive_kind = RendererPrimitiveKind::backdrop_blur,
        .command_index = commands_.backdrops.size()});
    commands_.backdrops.push_back(
        renderer_to_device_pixels(backdrop, state_->scale));
  }
  void draw_text(const TextDraw& text) override {
    commands_.draw_order.push_back({
        .primitive_kind = RendererPrimitiveKind::text,
        .command_index = commands_.text_draws.size()});
    commands_.text_draws.push_back(
        renderer_to_device_pixels(text, state_->scale));
  }
  void draw_text_selection(const TextSelectionDraw& selection) override {
    commands_.draw_order.push_back({
        .primitive_kind = RendererPrimitiveKind::text_selection,
        .command_index = commands_.selections.size()});
    commands_.selections.push_back(
        renderer_to_device_pixels(selection, state_->scale));
  }
  void draw_text_caret(const TextCaretDraw& caret) override {
    commands_.draw_order.push_back({
        .primitive_kind = RendererPrimitiveKind::text_caret,
        .command_index = commands_.carets.size()});
    commands_.carets.push_back(
        renderer_to_device_pixels(caret, state_->scale));
  }
  void upload_image(const ImageAsset& image) override {
    commands_.image_uploads.push_back(image);
  }
  void invalidate_image(ImageAssetId asset_id) override {
    commands_.image_invalidations.push_back(asset_id);
  }
  void draw_image(const ImageDraw& image) override {
    if (image.filter || image.mesh || image.compute || image.native_pass) commands_.has_passes = true;
    commands_.draw_order.push_back({
        .primitive_kind = RendererPrimitiveKind::image,
        .command_index = commands_.image_draws.size()});
    commands_.image_draws.push_back(
        renderer_to_device_pixels(image, state_->scale));
  }
  Result<void> request_pixel_capture() override {
    commands_.capture_requested = true;
    return {};
  }
  Result<void> present() override {
    if (presented_ || !resources_.pacing_slot) {
      return std::unexpected(Error{
          .code = ErrorCode::invalid_argument,
          .message = "Metal frame can only be presented once"});
    }

    // Failed recording may already have encoded writes to reusable scene
    // targets. Never append a retry to this command buffer.
    presented_ = true;
    MetalNativeCleanup cleanup{state_->native, commands_.native_targets};
    RendererFrameTimings timings = resources_.timings;
    const auto recording_started = Clock::now();
    if (auto ok = metal_prepare_effects(*state_, commands_); !ok) return ok;
    if (commands_.has_passes) {
      if (auto ok = metal_encode_offscreen_passes(resources_.command_buffer, *state_, commands_); !ok)
        return ok;
    }
    if (auto ok = metal_encode_scene_passes(resources_.command_buffer, *state_, commands_); !ok)
      return ok;
    if (!commands_.native_targets.empty()) {
      if (auto ok = metal_record_native_passes(resources_.command_buffer, commands_.native_targets); !ok)
        return ok;
    }
    // A rejected offscreen plan must not consume this frame's bitmap mutations.
    auto image_upload_bytes = metal_upload_images(*state_, commands_);
    if (!image_upload_bytes) return std::unexpected(image_upload_bytes.error());
    // A frame with a backdrop renders into the offscreen scene, which each
    // backdrop blurs up to that point, and is copied to the drawable at the
    // end. Other frames draw straight into the drawable.
    const bool offscreen = !commands_.backdrops.empty();
    if (offscreen) {
      auto targets = metal_ensure_backdrop_targets(
          *state_, resources_.drawable.texture.width, resources_.drawable.texture.height);
      if (!targets) return std::unexpected(targets.error());
    }
    MTLRenderPassDescriptor* pass =
        [MTLRenderPassDescriptor renderPassDescriptor];
    pass.colorAttachments[0].texture =
        offscreen ? state_->backdrop_scene : resources_.drawable.texture;
    pass.colorAttachments[0].loadAction = MTLLoadActionClear;
    pass.colorAttachments[0].storeAction = MTLStoreActionStore;
    pass.colorAttachments[0].clearColor = MTLClearColorMake(
        std::clamp(clear_color_.r, 0.0F, 1.0F),
        std::clamp(clear_color_.g, 0.0F, 1.0F),
        std::clamp(clear_color_.b, 0.0F, 1.0F),
        std::clamp(clear_color_.a, 0.0F, 1.0F));
    id<MTLRenderCommandEncoder> encoder =
        [resources_.command_buffer renderCommandEncoderWithDescriptor:pass];
    if (encoder == nil) {
      return std::unexpected(Error{
          .code = ErrorCode::frame_acquisition_failed,
          .message = "Metal render command encoder creation failed"});
    }
    std::size_t upload_byte_count = *image_upload_bytes;
    for (const MetalFrameDrawOrderEntry entry : commands_.draw_order) {
      auto encoded = metal_encode_frame_draw(
          resources_.command_buffer, encoder, *state_, commands_, entry);
      if (!encoded) return std::unexpected(encoded.error());
      upload_byte_count += *encoded;
    }
    [encoder endEncoding];
    if (offscreen) {
      auto copied = metal_encode_scene_copy(
          resources_.command_buffer, *state_, resources_.drawable.texture);
      if (!copied) return std::unexpected(copied.error());
    }
    renderer_add_frame_timing(
        timings,
        RendererFrameTimingStage::command_recording,
        elapsed_nanoseconds(recording_started));

    std::size_t capture_row_byte_count = 0;
    id<MTLBuffer> capture_buffer = nil;
    if (commands_.capture_requested) {
      capture_buffer = metal_encode_pixel_capture(
          *state_,
          resources_.command_buffer,
          resources_.drawable.texture,
          capture_row_byte_count);
      if (capture_buffer == nil) {
        return std::unexpected(Error{
            .code = ErrorCode::frame_acquisition_failed,
            .message = "Metal pixel capture buffer creation failed"});
      }
    }

    const auto submission_started = Clock::now();
    std::shared_ptr<MetalRendererState> state = state_;
    [resources_.command_buffer addCompletedHandler:^(id<MTLCommandBuffer> buffer) {
      if (buffer.status == MTLCommandBufferStatusError) state->scenes.failed.store(true);
      state->pacing.release();
    }];
    if (!commands_.compute_targets.empty())
      metal_observe_compute_completion(resources_.command_buffer, commands_);
    if (!commands_.native_targets.empty())
      metal_pin_native_passes(resources_.command_buffer, commands_);
    [resources_.command_buffer presentDrawable:resources_.drawable];
    [resources_.command_buffer commit];
    resources_.pacing_slot = false;
    if (commands_.capture_requested) {
      [resources_.command_buffer waitUntilCompleted];
      if (resources_.command_buffer.status != MTLCommandBufferStatusCompleted) {
        return std::unexpected(Error{
            .code = ErrorCode::frame_acquisition_failed,
            .message = "Metal pixel capture command buffer failed"});
      }
      state_->store_pixels(
          capture_buffer,
          static_cast<std::uint32_t>(resources_.drawable.texture.width),
          static_cast<std::uint32_t>(resources_.drawable.texture.height),
          capture_row_byte_count);
    }
    if (resources_.command_buffer.status == MTLCommandBufferStatusError) {
      return std::unexpected(Error{ErrorCode::frame_acquisition_failed, "Metal command buffer failed"});
    }
    metal_publish_scene_passes(state_->scenes, commands_.scene_targets);
    metal_publish_filter_passes(state_->filters, commands_.filter_targets);
    metal_publish_mesh_passes(state_->meshes, commands_.mesh_targets);
    metal_publish_compute_passes(state_->computes, commands_.compute_targets);
    metal_publish_native_passes(state_->native, commands_.native_targets);
    renderer_add_frame_timing(
        timings,
        RendererFrameTimingStage::queue_submission,
        elapsed_nanoseconds(submission_started));
    const std::vector<RendererCommandBatch> batches =
        metal_build_command_batches(commands_);
    state_->record_frame(
        timings,
        commands_,
        batches,
        upload_byte_count - *image_upload_bytes,
        *image_upload_bytes);
    return {};
  }

 private:
  std::shared_ptr<MetalRendererState> state_;
  MetalAcquiredFrame resources_;
  MetalFrameCommands commands_;
  Color clear_color_{.r = 0.08F, .g = 0.09F, .b = 0.10F, .a = 1.0F};
  bool presented_ = false;
};

}  // namespace

Result<MetalAcquiredFrame> MetalRendererState::acquire_frame() {
  const auto acquisition_started = Clock::now();
  if (!pacing.try_acquire()) {
    return std::unexpected(Error{
        .code = ErrorCode::frame_not_ready,
        .message = "Metal frame pacing limit reached"});
  }

  id<CAMetalDrawable> drawable = [layer nextDrawable];
  if (drawable == nil) {
    pacing.release();
    return std::unexpected(Error{
        .code = ErrorCode::frame_acquisition_failed,
        .message = "CAMetalLayer did not provide a drawable"});
  }
  id<MTLCommandBuffer> command_buffer = [command_queue commandBuffer];
  if (command_buffer == nil) {
    pacing.release();
    return std::unexpected(Error{
        .code = ErrorCode::frame_acquisition_failed,
        .message = "Metal command buffer creation failed"});
  }
  RendererFrameTimings timings;
  renderer_add_frame_timing(
      timings,
      RendererFrameTimingStage::image_acquisition,
      elapsed_nanoseconds(acquisition_started));
  return MetalAcquiredFrame{
      .drawable = drawable,
      .command_buffer = command_buffer,
      .frame_id = next_frame_id.fetch_add(1, std::memory_order_relaxed),
      .timings = timings,
      .pacing_slot = true};
}

Result<std::unique_ptr<RenderFrame>> make_metal_frame(
    std::shared_ptr<MetalRendererState> state) {
  auto resources = state->acquire_frame();
  if (!resources) return std::unexpected(resources.error());
  return std::make_unique<MetalFrame>(std::move(state), std::move(*resources));
}

}  // namespace cgpui
