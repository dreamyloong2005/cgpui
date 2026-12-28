#include "../renderer_device_pixels_internal.hpp"
#include "cgpui/renderer/planning/image_uploads.hpp"
#include "vulkan_internal.hpp"
#include "vulkan_popup_support_internal.hpp"

#include <algorithm>

namespace cgpui {
namespace {

class VulkanFrame final : public RenderFrame {
 public:
  explicit VulkanFrame(std::shared_ptr<VulkanRendererState> state)
      : state_(std::move(state)), generation_(state_->backend_info().device_generation) {}
#if defined(__linux__)
  ~VulkanFrame() override { state_->abandon_wayland_frame(*this); }
#endif

  void clear(Color color) override { if (!finished_) clear_color_ = color; }
  void draw_rect(const SolidRect& rect) override {
    append_draw(rects_, rect, RendererPrimitiveKind::solid_rect);
  }
  void draw_rounded_rect(const RoundedRectDraw& rect) override {
    append_draw(rounded_rects_, rect, RendererPrimitiveKind::rounded_rect);
  }
  void draw_box_shadow(const BoxShadowDraw& shadow) override {
    append_draw(box_shadows_, shadow, RendererPrimitiveKind::box_shadow);
  }
  void draw_effect(const EffectDraw& effect) override {
    if (finished_) return;
    if (!effect.program) return RenderFrame::draw_effect(effect);
    draw_order_.push_back({RendererPrimitiveKind::effect, custom_effects_.size()});
    custom_effects_.push_back(effect); // Preserve logical size as well as device-space bounds.
  }
  void draw_backdrop_blur(const BackdropBlurDraw& backdrop) override {
    if (!state_->backdrop_blur_support().supported) {
      RenderFrame::draw_backdrop_blur(backdrop);  // typed fallback: tint only
      return;
    }
    append_draw(backdrops_, backdrop, RendererPrimitiveKind::backdrop_blur);
  }
  void draw_text(const TextDraw& text) override {
    append_draw(text_draws_, text, RendererPrimitiveKind::text);
  }
  void draw_text_selection(const TextSelectionDraw& selection) override {
    append_draw(
        text_selections_, selection, RendererPrimitiveKind::text_selection);
  }
  void draw_text_caret(const TextCaretDraw& caret) override {
    append_draw(text_carets_, caret, RendererPrimitiveKind::text_caret);
  }
  void draw_image(const ImageDraw& image) override {
    append_draw(image_draws_, image, RendererPrimitiveKind::image);
  }
  void upload_image(const ImageAsset& image) override;
  void invalidate_image(ImageAssetId asset_id) override;
  Result<void> request_pixel_capture() override;
  Result<void> present() override;

 private:
  template <typename Draw>
  void append_draw(
      std::vector<Draw>& draws,
      const Draw& draw,
      RendererPrimitiveKind primitive_kind) {
    if (finished_) return;
    draw_order_.push_back(VulkanFrameDrawOrderEntry{
        .primitive_kind = primitive_kind,
        .command_index = draws.size(),
    });
    // Draws are logical pixels; the swapchain is device pixels.
    draws.push_back(renderer_to_device_pixels(draw, state_->scale()));
  }

  std::shared_ptr<VulkanRendererState> state_;
  std::uint64_t generation_ = 0;
  Color clear_color_{.r = 0.08F, .g = 0.09F, .b = 0.10F, .a = 1.0F};
  std::vector<SolidRect> rects_;
  std::vector<RoundedRectDraw> rounded_rects_;
  std::vector<BoxShadowDraw> box_shadows_;
  std::vector<EffectDraw> custom_effects_;
  std::vector<BackdropBlurDraw> backdrops_;
  std::vector<TextDraw> text_draws_;
  std::vector<TextSelectionDraw> text_selections_;
  std::vector<TextCaretDraw> text_carets_;
  std::vector<ImageDraw> image_draws_;
  std::vector<ImageUploadBatch> image_uploads_;
  std::vector<ImageAssetId> image_invalidations_;
  std::vector<VulkanFrameDrawOrderEntry> draw_order_;
  bool capture_requested_ = false;
  bool finished_ = false;
};

class VulkanRenderer final : public Renderer {
 public:
  explicit VulkanRenderer(std::shared_ptr<VulkanRendererState> state)
      : state_(std::move(state)) {}
  ~VulkanRenderer() override { if (state_.use_count() > 1) state_->close_native_passes(); }

  Result<void> resize(Size framebuffer_size, DpiScale scale) override {
    return state_->resize(framebuffer_size, scale);
  }

  Result<std::unique_ptr<RenderFrame>> begin_frame() override {
    if (auto result = state_->require_live_device(); !result)
      return std::unexpected(result.error());
    auto frame = std::make_unique<VulkanFrame>(state_);
#if defined(__linux__)
    if (auto ready = state_->admit_wayland_frame(*frame); !ready)
      return std::unexpected(ready.error());
#endif
    return frame;
  }

  RendererBackendInfo backend_info() const override { return state_->backend_info(); }

  [[nodiscard]] const RendererFrameDiagnosticSnapshot*
  last_frame_diagnostic_snapshot() const override {
    return state_->last_frame_diagnostic_snapshot();
  }
  [[nodiscard]] const RendererFramePixels* last_frame_pixels() const override {
    return state_->last_frame_pixels();
  }
  [[nodiscard]] RendererSurfaceComposition surface_composition()
      const override {
    return state_->surface_composition();
  }
  [[nodiscard]] RendererEffectSupport backdrop_blur_support() const override {
    return state_->backdrop_blur_support();
  }
  RendererEffectSupport effect_support() const override { return {.supported = true}; }
  Result<void> prepare_effect(const EffectHandle& program) override {
    return state_->prepare_effect(program);
  }
  [[nodiscard]] bool popup_windows_supported() const override {
    return vulkan_popup_windows_supported();
  }
  Result<RendererSurfaceComposition> set_transparent_surface(bool transparent) override {
    return state_->set_transparent_surface(transparent);
  }

 private:
  std::shared_ptr<VulkanRendererState> state_;
};

} // namespace

const RendererFrameDiagnosticSnapshot*
VulkanRendererState::last_frame_diagnostic_snapshot() const {
  return has_frame_diagnostic_snapshot_
             ? &last_frame_diagnostic_snapshot_
             : nullptr;
}

void VulkanFrame::upload_image(const ImageAsset& image) {
  if (finished_) return;
  const std::span<const ImageAsset> assets(&image, 1);
  std::vector<ImageUploadBatch> batches = plan_image_uploads(assets);
  if (batches.empty()) {
    return;
  }
  const auto existing = std::ranges::find_if(
      image_uploads_,
      [&](const ImageUploadBatch& candidate) {
        return candidate.image.id == batches.front().image.id;
      });
  if (existing == image_uploads_.end()) {
    image_uploads_.push_back(std::move(batches.front()));
  } else {
    *existing = std::move(batches.front());
  }
}

void VulkanFrame::invalidate_image(ImageAssetId asset_id) {
  if (finished_) return;
  if (asset_id.value == 0 ||
      std::ranges::find(image_invalidations_, asset_id) !=
          image_invalidations_.end()) {
    return;
  }
  image_invalidations_.push_back(asset_id);
}

Result<void> VulkanFrame::request_pixel_capture() {
  if (finished_) return std::unexpected(vulkan_error(ErrorCode::invalid_argument,
      "Vulkan frame has already finished"));
  if (auto result = state_->request_pixel_capture(); !result) {
    return result;
  }
  capture_requested_ = true;
  return {};
}

Result<void> VulkanFrame::present() {
  if (auto result = state_->require_live_device(); !result) return result;
  if (generation_ != state_->backend_info().device_generation)
    return std::unexpected(vulkan_error(ErrorCode::frame_retry_required,
        "Vulkan frame belongs to a retired device; acquire a new frame"));
  if (finished_) return std::unexpected(vulkan_error(ErrorCode::invalid_argument,
      "Vulkan frame has already finished"));
  finished_ = true; // Prepare transfers accepted image bytes into the recovery cache.
#if defined(__linux__)
  if (auto claimed = state_->claim_wayland_frame(*this); !claimed) return claimed;
#endif
  return state_->present_frame(
      clear_color_,
      draw_order_,
      rects_,
      rounded_rects_,
      custom_effects_,
      box_shadows_,
      backdrops_,
      text_draws_,
      text_selections_,
      text_carets_,
      image_draws_,
      image_uploads_,
      image_invalidations_,
      capture_requested_);
}

Result<std::unique_ptr<Renderer>> create_vulkan_renderer(const RenderSurfaceDescriptor& descriptor) {
  return vulkan_window_renderer(descriptor, false);
}

Result<std::unique_ptr<Renderer>> vulkan_window_renderer(const RenderSurfaceDescriptor& descriptor, bool producer) {
  if (descriptor.framebuffer_size.width <= 0.0F ||
      descriptor.framebuffer_size.height <= 0.0F) {
    return std::unexpected(Error{
        .code = ErrorCode::renderer_initialization_failed,
        .message = "Vulkan renderer requires a non-empty framebuffer",
    });
  }

  auto state = VulkanRendererState::create(descriptor, producer);
  if (!state) return std::unexpected(state.error());
  return std::make_unique<VulkanRenderer>(std::move(*state));
}

} // namespace cgpui
