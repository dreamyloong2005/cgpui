#include "dx12_image_request_validation_internal.hpp"
#include "../renderer_image_validation_internal.hpp"
#include <unordered_map>

namespace cgpui {
Result<bool> dx12_validate_image_request_identities(std::span<const Dx12DrawCommand> draws) {
  bool offscreen = false;
  std::unordered_map<std::uint64_t, ImageAssetDescriptor> identities;
  for (const auto& command : draws) {
    const auto* pending = std::get_if<Dx12PendingImageDraw>(&command.payload);
    if (!pending) continue;
    if (pending->image.scene || pending->image.filter || pending->image.mesh ||
        pending->image.compute || pending->image.native_pass) {
      offscreen = true;
      continue; // Offscreen identity is not an image allocation.
    }
    const auto& asset = pending->image.asset;
    const auto [entry, inserted] = identities.emplace(asset.id.value, asset);
    if (!inserted && !renderer_same_image_allocation(entry->second, asset))
      return std::unexpected(Error{.code = ErrorCode::invalid_argument,
          .message = "DX12 image draw requests conflict for one asset id"});
  }
  return offscreen;
}
} // namespace cgpui
