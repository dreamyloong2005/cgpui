#include "../native/native_factory_internal.hpp"

#include <utility>

namespace cgpui {

Result<NativePass::Handle> make_vulkan_native_pass(
    NativePassDescriptor desc, std::shared_ptr<void> state, VulkanNativeRecorder record) {
  return detail::NativeFactory::make(desc, std::move(state), record);
}

} // namespace cgpui
