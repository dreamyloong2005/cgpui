#pragma once

#include "../native_state_internal.hpp"

namespace cgpui::detail {

struct NativeFactory {
  static Result<NativePass::Handle> make(NativePassDescriptor desc, std::shared_ptr<void> payload,
                                          NativeRecorder recorder);
};

} // namespace cgpui::detail
