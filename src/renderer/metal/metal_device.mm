#include "metal_renderer_internal.hpp"

namespace cgpui {
namespace {

class MetalRenderer final : public Renderer {
 public:
  explicit MetalRenderer(std::shared_ptr<MetalRendererState> state)
      : state_(std::move(state)) {}

  ~MetalRenderer() override { metal_close_native_passes(state_->native); }

  Result<void> resize(Size framebuffer_size, DpiScale scale) override {
    return state_->resize(framebuffer_size, scale);
  }

  Result<std::unique_ptr<RenderFrame>> begin_frame() override {
    return make_metal_frame(state_);
  }

  RendererBackendInfo backend_info() const override {
    const char* name = state_->device.name.UTF8String;
    return RendererBackendInfo{
        .backend = RendererBackend::metal,
        .adapter_name = name != nullptr ? name : "",
        .device_generation = 1};
  }

  const RendererFrameDiagnosticSnapshot*
  last_frame_diagnostic_snapshot() const override {
    return state_->snapshot();
  }

  const RendererFramePixels* last_frame_pixels() const override {
    return state_->pixels();
  }

  RendererEffectSupport backdrop_blur_support() const override {
    return RendererEffectSupport{.supported = true};
  }
  RendererEffectSupport effect_support() const override {
    return RendererEffectSupport{.supported = true};
  }
  Result<void> prepare_effect(const EffectHandle& program) override {
    auto pipeline = metal_effect_pipeline(*state_, program);
    if (!pipeline) return std::unexpected(pipeline.error());
    return {};
  }
  bool popup_windows_supported() const override {
    return true;
  }

  RendererSurfaceComposition surface_composition() const override {
    return metal_surface_composition(*state_);
  }

  Result<RendererSurfaceComposition> set_transparent_surface(
      bool transparent) override {
    return metal_set_transparent_surface(*state_, transparent);
  }

 private:
  std::shared_ptr<MetalRendererState> state_;
};

}  // namespace

Result<std::shared_ptr<MetalRendererState>> create_metal_renderer_state(
    const RenderSurfaceDescriptor& descriptor) {
  const auto* surface =
      std::get_if<MetalSurfaceHandle>(&descriptor.native_surface);
  if (surface == nullptr) {
    return std::unexpected(Error{
        .code = ErrorCode::renderer_initialization_failed,
        .message = "Metal renderer requires a Metal native surface"});
  }
  if (surface->layer == nullptr) {
    return std::unexpected(Error{
        .code = ErrorCode::renderer_initialization_failed,
        .message = "Metal renderer requires a non-null CAMetalLayer"});
  }

  auto state = std::make_shared<MetalRendererState>();
  state->layer = (__bridge CAMetalLayer*)surface->layer;
  state->device = MTLCreateSystemDefaultDevice();
  if (state->device == nil) {
    return std::unexpected(Error{
        .code = ErrorCode::renderer_initialization_failed,
        .message = "MTLCreateSystemDefaultDevice failed"});
  }
  state->command_queue = [state->device newCommandQueue];
  if (state->command_queue == nil) {
    return std::unexpected(Error{
        .code = ErrorCode::renderer_initialization_failed,
        .message = "Metal command queue creation failed"});
  }
  if (auto configured = configure_metal_surface(
          *state,
          descriptor.framebuffer_size,
          descriptor.scale,
          descriptor.transparent_background);
      !configured) {
    return std::unexpected(configured.error());
  }
  if (auto pipelines = initialize_metal_pipeline_library(*state); !pipelines) {
    return std::unexpected(pipelines.error());
  }
  return state;
}

std::unique_ptr<Renderer> make_metal_renderer(
    std::shared_ptr<MetalRendererState> state) {
  return std::make_unique<MetalRenderer>(std::move(state));
}

}  // namespace cgpui
