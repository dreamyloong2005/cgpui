#pragma once

#include "native_submission_internal.hpp"
#include "external_submission_internal.hpp"

#include <mutex>
#include <variant>

namespace cgpui {

using NativeRecorder = std::variant<Dx12NativeRecorder, VulkanNativeRecorder, MetalNativeRecorder,
                                    Dx12ImageProvider, VulkanImageProvider, MetalImageProvider>;

struct NativePass::State {
  std::shared_ptr<void> payload;
  NativeRecorder recorder;
  std::mutex mutex;
  std::weak_ptr<detail::NativeDevice> device;
  bool bound = false;
};

} // namespace cgpui
