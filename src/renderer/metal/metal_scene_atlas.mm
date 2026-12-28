#include "metal_scene_internal.hpp"
#include "../scene_image_observer_internal.hpp"

#include "cgpui/renderer/scene_pass.hpp"

namespace cgpui {

Result<void> metal_prepare_scene_atlas(id<MTLDevice> device, MetalSceneTarget& target,
                                      const ScenePass& scene) {
  if (target.atlas != nil && target.atlas_source.lock() == scene.atlas) return {};
  // Never write through a texture that an earlier in-flight encoder might
  // still sample. A new immutable realization is published with the target.
  const auto& src = *scene.atlas;
  auto* descriptor = [MTLTextureDescriptor texture2DDescriptorWithPixelFormat:MTLPixelFormatRGBA8Unorm
                                                                      width:src.width
                                                                     height:src.height
                                                                  mipmapped:NO];
  descriptor.usage = MTLTextureUsageShaderRead;
  descriptor.storageMode = device.hasUnifiedMemory ? MTLStorageModeShared : MTLStorageModeManaged;
  id<MTLTexture> texture = [device newTextureWithDescriptor:descriptor];
  if (texture == nil)
    return std::unexpected(Error{ErrorCode::renderer_initialization_failed,
                                 "Metal scene texture allocation failed"});
  if (auto* observer = detail::SceneImageObserver::current)
    observer->native_texture(detail::SceneImage::atlas, (__bridge void*)texture);
  [texture replaceRegion:MTLRegionMake2D(0, 0, src.width, src.height)
             mipmapLevel:0
               withBytes:src.rgba.data()
             bytesPerRow:src.width * 4];
  target.atlas = texture;
  target.atlas_source = scene.atlas;
  target.atlas_upload = true;
  return {};
}

} // namespace cgpui
