#pragma once

#include "cgpui/core/error.hpp"
#include "cgpui/renderer/planning.hpp"
#include "cgpui/renderer/renderer_backend_info.hpp"
#include "cgpui/renderer/renderer_frame_diagnostic_snapshot.hpp"
#include "cgpui/renderer/renderer_frame_pixels.hpp"
#include "cgpui/renderer/renderer_surface_composition.hpp"

#include <memory>
#include <span>
#include <vector>

namespace cgpui {

struct EffectDraw;
class EffectProgram;

class RenderFrame {
 public:
  virtual ~RenderFrame() = default;
  virtual void clear(Color color) = 0;
  virtual void draw_rect(const SolidRect& rect) = 0;
  // Custom renderers default to the caller-provided solid rectangle.
  virtual void draw_effect(const EffectDraw& effect);
  virtual void draw_rounded_rect(const RoundedRectDraw& rect) { (void)rect; }
  virtual void draw_box_shadow(const BoxShadowDraw& shadow) { (void)shadow; }
  // Backends without backdrop blur draw the tint only.
  virtual void draw_backdrop_blur(const BackdropBlurDraw& backdrop);
  virtual void draw_text(const TextDraw& text) { (void)text; }
  virtual void draw_text_selection(const TextSelectionDraw& selection) {
    (void)selection;
  }
  virtual void draw_text_caret(const TextCaretDraw& caret) { (void)caret; }
  // Image-capable implementations copy upload bytes into a frame-owned batch.
  // Its final upload per ID supplies every draw in this frame; invalidations
  // apply before uploads regardless of recording order. Unpresented batches
  // are discarded; failure after processing starts does not promise rollback.
  virtual void upload_image(const ImageAsset& image) { (void)image; }
  virtual void invalidate_image(ImageAssetId asset_id) { (void)asset_id; }
  // DX12/Vulkan omit valid images whose pixels are unavailable and continue the
  // frame; visible omissions remain missing_submission_resource diagnostics.
  // Invalid input/descriptor mismatches and native failures still fail Present.
  // Layout metadata is not image readiness; actual final uploads validate bytes.
  // Metal has not yet adopted this missing-image contract.
  virtual void draw_image(const ImageDraw& image) { (void)image; }
  // Optional; the default implementation reports unsupported_platform.
  // Only successful Present may publish a requested capture.
  virtual Result<void> request_pixel_capture();
  // renderer_recovery_pending terminates this frame without successful Present.
  // Discard it and retry from begin_frame later; it is not completed recovery.
  // Built-in DX12/Vulkan frames are single-use: every Present attempt finishes
  // the frame. A retry acquires and records a new frame, never replays this object.
  virtual Result<void> present() = 0;
};

class Renderer {
 public:
  virtual ~Renderer() = default;

  // renderer_recovery_pending means the requested size/scale is not yet applied.
  // Retain the latest request and retry it before drawing at the new extent.
  virtual Result<void> resize(Size framebuffer_size, DpiScale scale) = 0;
  // frame_not_ready means no frame was acquired and no work submitted; callers
  // should arrange a future attempt without a busy loop. It is begin-only:
  // present/resize must not use it. frame_retry_required retains recovery semantics.
  // renderer_recovery_pending also acquires no frame, but denotes unfinished
  // device recovery rather than presentation admission; retry with a delay.
  virtual Result<std::unique_ptr<RenderFrame>> begin_frame() = 0;
  [[nodiscard]] virtual RendererBackendInfo backend_info() const;
  [[nodiscard]] virtual const RendererFrameDiagnosticSnapshot*
  last_frame_diagnostic_snapshot() const;
  // Capture-capable built-in backends retain the last successful requested
  // capture on an unchanged valid surface/device, including uncaptured or failed
  // frames; null before the first success. Resize/surface reset/device recovery
  // may invalidate it. Custom renderers opt in; the base returns null.
  // Borrowed storage: copy before later renderer/frame operations or destruction.
  [[nodiscard]] virtual const RendererFramePixels* last_frame_pixels() const;
  [[nodiscard]] virtual RendererSurfaceComposition surface_composition() const;
  [[nodiscard]] virtual RendererEffectSupport backdrop_blur_support() const;
  [[nodiscard]] virtual RendererEffectSupport effect_support() const;
  // Between frames, on the owning thread. Prepare without submitting or
  // changing active draws. Retain the same program handle for subsequent use.
  [[nodiscard]] virtual Result<void> prepare_effect(const std::shared_ptr<const EffectProgram>& program);
  // Whether this backend supports independent transparent popup windows.
  // The runtime also requires platform support. Custom renderers opt in;
  // this does not select an OS-specific presentation mode.
  [[nodiscard]] virtual bool popup_windows_supported() const;
  // Recreates the presentation surface with or without alpha composition.
  virtual Result<RendererSurfaceComposition> set_transparent_surface(
      bool transparent);
};

Result<std::unique_ptr<Renderer>> create_renderer(
    const RenderSurfaceDescriptor& descriptor);
} // namespace cgpui
