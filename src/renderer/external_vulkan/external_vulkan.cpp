#include "../native/native_factory_internal.hpp"

#include <utility>

namespace cgpui {

Result<NativePass::Handle> make_vulkan_external_image(
    ExternalImageDescriptor desc, std::shared_ptr<void> state, VulkanImageProvider acquire) {
  return detail::NativeFactory::make({desc.width, desc.height, desc.format}, std::move(state), acquire);
}

} // namespace cgpui
