#include "dx12_image_cache_internal.hpp"
#include "cgpui/renderer/image_cache_age.hpp"
#include <utility>

namespace cgpui {
Result<void> Dx12ImageCache::upload(Dx12State& state, ImageAsset image) {
  if (image.id.value == 0 || image.bitmap.format != ImageFormat::rgba8_unorm) {
    return std::unexpected(Error{.code = ErrorCode::invalid_argument,
        .message = "DX12 image upload requires a nonzero asset id and RGBA8 pixels"});
  }
  const auto descriptor = describe_image_asset(image);
  auto texture = dx12_create_texture(state, std::move(image.bitmap));
  if (!texture) return std::unexpected(texture.error());
  const auto stored = entries_.insert_or_assign(
      descriptor.id.value, Entry{descriptor, std::move(*texture)}).first;
  retention_.track(stored->second.texture);
  return {};
}

void Dx12ImageCache::invalidate(ImageAssetId id) { entries_.erase(id.value); }

Result<std::optional<Dx12TextureHandle>> Dx12ImageCache::lookup(const ImageAssetDescriptor& descriptor) {
  if (!descriptor.id.value || !descriptor.pixel_width || !descriptor.pixel_height ||
      descriptor.format != ImageFormat::rgba8_unorm ||
      descriptor.pixel_width > D3D12_REQ_TEXTURE2D_U_OR_V_DIMENSION ||
      descriptor.pixel_height > D3D12_REQ_TEXTURE2D_U_OR_V_DIMENSION)
    return std::unexpected(Error{.code = ErrorCode::invalid_argument,
        .message = "DX12 image lookup requires a valid identity, extent and format"});
  const auto found = entries_.find(descriptor.id.value);
  if (found == entries_.end()) return std::optional<Dx12TextureHandle>{};
  auto& entry = found->second;
  if (entry.descriptor.pixel_width != descriptor.pixel_width ||
      entry.descriptor.pixel_height != descriptor.pixel_height ||
      entry.descriptor.format != descriptor.format) {
    return std::unexpected(Error{.code = ErrorCode::invalid_argument,
        .message = "DX12 image draw descriptor does not match its uploaded asset"});
  }
  entry.touched = true;
  return std::optional<Dx12TextureHandle>{entry.texture};
}

Result<Dx12TextureHandle> Dx12ImageCache::find(const ImageAssetDescriptor& descriptor) {
  auto found = lookup(descriptor);
  if (!found) return std::unexpected(found.error());
  if (!*found) return std::unexpected(Error{.code = ErrorCode::invalid_argument,
      .message = "DX12 image draw requires a previously uploaded asset"});
  return **found;
}

void Dx12ImageCache::finish_frame() noexcept {
  for (auto entry = entries_.begin(); entry != entries_.end();) {
    auto& value = entry->second;
    if (value.touched) value.idle_frames = 0;
    else ++value.idle_frames;
    value.touched = false;
    if (value.idle_frames > image_cache_idle_frames) entry = entries_.erase(entry);
    else ++entry;
  }
}
Dx12ImageRetentionSample Dx12ImageCache::retained_image_payload() noexcept {
  return retention_.sample();
}
} // namespace cgpui
