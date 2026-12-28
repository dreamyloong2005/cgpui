#include "../native/native_factory_internal.hpp"

#include <utility>

namespace cgpui {

Result<NativePass::Handle> make_dx12_native_pass(
    NativePassDescriptor desc, std::shared_ptr<void> state, Dx12NativeRecorder record) {
  return detail::NativeFactory::make(desc, std::move(state), record);
}

} // namespace cgpui
