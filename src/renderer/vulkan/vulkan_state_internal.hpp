#pragma once

#include "vulkan_backdrop_blur_resources_internal.hpp"
#include "vulkan_composition_presenter_internal.hpp"
#include "vulkan_compute_frame_internal.hpp"
#include "vulkan_damage_history_internal.hpp"
#include "vulkan_device_internal.hpp"
#include "vulkan_filter_frame_internal.hpp"
#include "vulkan_frame_command_reuse_internal.hpp"
#include "vulkan_frame_diagnostic_snapshot_internal.hpp"
#include "vulkan_frame_draw_order_internal.hpp"
#include "vulkan_frame_effects_internal.hpp"
#include "vulkan_frame_pixel_capture_internal.hpp"
#include "vulkan_glyph_atlas_draw_bindings_internal.hpp"
#include "vulkan_glyph_atlas_resources_internal.hpp"
#include "vulkan_glyph_atlas_uploads_internal.hpp"
#include "vulkan_image_texture_resources_internal.hpp"
#include "vulkan_image_retention_internal.hpp"
#include "vulkan_image_texture_uploads_internal.hpp"
#include "vulkan_image_vertex_buffer_internal.hpp"
#include "vulkan_mesh_frame_internal.hpp"
#include "vulkan_native_frame_internal.hpp"
#include "vulkan_present_pacing_internal.hpp"
#include "vulkan_rounded_rect_buffers_internal.hpp"
#include "vulkan_scene_frame_internal.hpp"
#include "vulkan_swapchain_internal.hpp"
#include "vulkan_text_vertex_buffer_internal.hpp"

#include <optional>
#include <string_view>

namespace cgpui {

class VulkanRendererState final {
 public:
  static Result<std::shared_ptr<VulkanRendererState>> create(
      RenderSurfaceDescriptor descriptor, bool producer = false);

  Result<void> resize(Size framebuffer_size, DpiScale scale);
  void close_native_passes();
  Result<void> admit_wayland_frame(const RenderFrame& frame);
  void abandon_wayland_frame(const RenderFrame& frame);
  Result<void> claim_wayland_frame(const RenderFrame& frame);
  [[nodiscard]] Result<void> require_live_device() const;
  // Device pixels per logical pixel for the current surface.
  [[nodiscard]] DpiScale scale() const;
  [[nodiscard]] RendererBackendInfo backend_info() const;
  [[nodiscard]] const RendererFrameDiagnosticSnapshot*
  last_frame_diagnostic_snapshot() const;
  Result<void> request_pixel_capture() const;
  [[nodiscard]] const RendererFramePixels* last_frame_pixels() const;
  [[nodiscard]] RendererSurfaceComposition surface_composition() const;
  [[nodiscard]] RendererEffectSupport backdrop_blur_support() const;
  Result<void> prepare_effect(const EffectHandle& program);
  Result<RendererSurfaceComposition> set_transparent_surface(bool transparent);
  Result<void> present_frame(
      Color color,
      std::span<const VulkanFrameDrawOrderEntry> draw_order,
      std::span<const SolidRect> rects,
      std::span<const RoundedRectDraw> rounded_rects,
      std::span<const EffectDraw> custom_effects,
      std::span<const BoxShadowDraw> box_shadows,
      std::span<const BackdropBlurDraw> backdrops,
      std::span<const TextDraw> text_draws,
      std::span<const TextSelectionDraw> text_selections,
      std::span<const TextCaretDraw> text_carets,
      std::span<const ImageDraw> image_draws,
      std::span<ImageUploadBatch> image_uploads,
      std::span<const ImageAssetId> image_invalidations,
      bool capture_requested);

 private:
  explicit VulkanRendererState(RenderSurfaceDescriptor descriptor);
  ~VulkanRendererState();

  void destroy_swapchain_resources(VulkanSwapchainResources& resources);
  void destroy_sync_objects();
  void destroy_swapchain();
  void install_swapchain(VulkanSwapchainResources&& resources);
  std::vector<VulkanFrameCommandReuseState> prepare_swapchain_install(
      VulkanSwapchainResources& resources);
  Result<void> create_device_resources();
  [[nodiscard]] VkResult destroy_device_resources(bool wait_idle);
  enum class LossSite { operation, idle_wait };
  struct SurfaceIdle { VkResult status; LossSite site; };
  [[nodiscard]] SurfaceIdle wait_for_surface_idle() const;
  Result<void> recover_after_device_loss(VkResult failure, std::string_view message,
                                         LossSite site = LossSite::operation);

  Result<void> create_command_pool();
  Result<void> create_sync_objects();
  Result<void> create_render_finished_semaphores();
  void destroy_render_finished_semaphores();
  Result<void> wait_for_present_pacing();
  Result<bool> complete_frame_acquisition(VkResult acquired);
  VkResult submit_frame(
      VkCommandBuffer command_buffer,
      VkSemaphore render_finished);
  Result<VulkanFramePixelCaptureCommand> prepare_frame_pixel_capture(
      bool capture_requested,
      VkImage image);
  Result<void> complete_frame_pixel_capture(
      const VulkanFramePixelCaptureCommand& capture);
  Result<void> prepare_glyph_atlas_frame(
      std::span<const TextDraw> text_draws);
  Result<void> prepare_solid_rect_frame(
      std::span<const SolidRect> rects);
  Result<void> prepare_rounded_rect_frame(
      std::span<const RoundedRectDraw> rounded_rects);
  Result<void> prepare_effect_frame(
      std::span<const BoxShadowDraw> box_shadows,
      std::span<const BackdropBlurDraw> backdrops);
  [[nodiscard]] VulkanFrameEffects frame_effects() const;
  [[nodiscard]] RendererBackdropBlurDiagnostics backdrop_blur_diagnostics()
      const;
  Result<void> prepare_image_texture_frame(
      std::span<const ImageDraw> image_draws,
      std::span<ImageUploadBatch> image_uploads,
      std::span<const ImageAssetId> image_invalidations);
  void commit_image_texture_frame();
  void commit_glyph_atlas_frame();
  Result<void> recover_after_failed_submit(std::string message);
  Result<void> recover_after_failed_record(std::string message);
  Result<void> recover_after_failed_acquire(
      ErrorCode code,
      std::string message,
      bool block_presentation);
  Result<void> recover_after_failed_present(std::string message);
  Result<void> recover_swapchain_after_surface_status();

  Result<void> create_swapchain();
  Result<VulkanSwapchainResources> create_swapchain_resources(
      VkSwapchainKHR old_swapchain,
      bool* retired_old_swapchain = nullptr);
  Result<void> create_swapchain_targets(
      VulkanSwapchainResources& resources, bool partial_redraw = false);
  // Win32 composition surfaces (popup windows) present through
  // DirectComposition instead of a swapchain (vulkan_composition_*.cpp).
  [[nodiscard]] bool composition_surface() const;
  Result<void> select_composition_device(VkPhysicalDevice preferred);
  Result<VulkanSwapchainResources> create_composition_resources(
      bool* retired_old_swapchain);
  // The layout a frame leaves its image in: present source for swapchain
  // images, the attachment layout the composition release starts from.
  [[nodiscard]] VkImageLayout presented_image_layout() const;
  Result<void> populate_swapchain_images(
      VulkanSwapchainResources& resources);
  Result<void> create_swapchain_image_views(
      VulkanSwapchainResources& resources);
  Result<void> create_swapchain_render_pass(
      VulkanSwapchainResources& resources, bool partial_redraw);
  Result<void> create_swapchain_framebuffers(
      VulkanSwapchainResources& resources);
  Result<void> allocate_swapchain_command_buffers(
      VulkanSwapchainResources& resources);

  Result<void> create_instance();
  Result<void> initialize_device_selection();
  Result<void> create_surface();
  Result<VulkanQueueFamilySearch> find_queue_families(
      VkPhysicalDevice device) const;
  Result<bool> has_device_extension(
      VkPhysicalDevice device,
      const char* extension_name) const;
  Result<void> select_physical_device(VkPhysicalDevice preferred = VK_NULL_HANDLE);
  Result<void> create_device();

  RenderSurfaceDescriptor descriptor_;
  std::optional<std::uint32_t> requested_device_index_;
  VkInstance instance_ = VK_NULL_HANDLE;
  VkSurfaceKHR surface_ = VK_NULL_HANDLE;
  VkPhysicalDevice physical_device_ = VK_NULL_HANDLE;
  VkDevice device_ = VK_NULL_HANDLE;
  std::uint64_t device_generation_ = 0;
  bool device_recovery_terminal_ = false;
  std::optional<Error> device_recovery_error_;
  std::uint32_t graphics_queue_family_ = 0;
  std::uint32_t present_queue_family_ = 0;
  VkQueue graphics_queue_ = VK_NULL_HANDLE;
  VkQueue present_queue_ = VK_NULL_HANDLE;
  VkSwapchainKHR swapchain_ = VK_NULL_HANDLE;
  std::unique_ptr<VulkanCompositionPresenter> composition_;
  VkFormat swapchain_format_ = VK_FORMAT_UNDEFINED;
  VkExtent2D swapchain_extent_{};
  VkImageUsageFlags swapchain_image_usage_ = 0;
  VulkanPresentPacingPlan present_pacing_{};
  std::vector<VkImage> swapchain_images_;
  std::vector<VkImageView> swapchain_image_views_;
  VkRenderPass render_pass_ = VK_NULL_HANDLE;
  VkRenderPass damage_pass_ = VK_NULL_HANDLE;
  VulkanDamageHistory damage_history_;
  VulkanImagePipelineResources image_pipeline_resources_;
  VulkanTextPipelineResources text_pipeline_resources_;
  VulkanRoundedRectPipelineResources rounded_rect_pipeline_resources_;
  VulkanRoundedRectPipelineResources box_shadow_pipeline_resources_;
  std::vector<VkFramebuffer> framebuffers_;
  VkCommandPool command_pool_ = VK_NULL_HANDLE;
  std::vector<VkCommandBuffer> command_buffers_;
  std::vector<VulkanFrameCommandReuseState> command_reuse_states_;
  // One frame in flight (in_flight_): one image-available semaphore. The
  // presentation engine holds a render-finished semaphore until its image
  // is acquired again, so there is one per swapchain image.
  VkSemaphore image_available_ = VK_NULL_HANDLE;
  struct WaylandImage {
    const RenderFrame* borrower; // identity only, never dereferenced
    std::uint32_t index;
    VkResult status;
    RendererFrameTimings timings;
  };
  std::optional<WaylandImage> wayland_image_;
  std::vector<VkSemaphore> render_finished_;
  VkFence in_flight_ = VK_NULL_HANDLE;
  GlyphCache glyph_cache_;
  GlyphAtlasProductionResourceState glyph_atlas_plan_state_;
  GlyphAtlasProductionResourceState pending_glyph_atlas_plan_state_;
  VulkanGlyphAtlasResources glyph_atlas_resources_;
  VulkanGlyphAtlasUploadResources glyph_atlas_uploads_;
  VulkanImageTextureResources image_texture_resources_;
  VulkanSceneFrame scenes_;
  VulkanFilterFrame filters_;
  VulkanMeshFrame meshes_;
  VulkanComputeFrame computes_;
  VulkanNativeFrame native_;
  VulkanImageTextureUploadResources image_texture_uploads_;
  std::vector<VulkanRetainedImage> retained_image_uploads_;
  bool image_restore_pending_ = false;
  VulkanImageVertexBufferResources image_vertex_buffer_;
  std::vector<TexturedGlyphQuad> glyph_atlas_draw_quads_;
  std::vector<VulkanGlyphAtlasDrawBinding> glyph_atlas_draw_bindings_;
  VulkanTextVertexBufferResources text_vertex_buffer_;
  VulkanRoundedRectBufferResources solid_rect_buffers_;
  VulkanRoundedRectBufferResources rounded_rect_buffers_;
  VulkanRoundedRectBufferResources box_shadow_buffers_;
  VulkanCustomEffects custom_effects_;
  VulkanBackdropBlurResources backdrop_blur_resources_;
  VulkanBackdropBlurPlan backdrop_blur_plan_;
  std::vector<RendererCommandBatch> last_command_batches_;
  RendererUploadByteCounts pending_frame_upload_bytes_;
  RendererFrameDiagnosticSnapshot last_frame_diagnostic_snapshot_;
  VulkanFramePixelCaptureResources frame_pixel_capture_;
  RendererSurfaceComposition surface_composition_;
  bool has_frame_diagnostic_snapshot_ = false;
  bool presentation_blocked_ = false;
};

} // namespace cgpui
