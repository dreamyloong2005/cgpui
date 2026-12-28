#pragma once

#include "cgpui/renderer/native_pass.hpp"

namespace cgpui {

// Borrowed __bridge pointers to the Metal device, active render command
// encoder and its cleared RGBA8 UNORM color texture, only during recording.
// Do not end encoding, commit, retain or release handles, or re-enter CGPUI.
struct MetalNativeContext {
  void* device;
  void* encoder;
  void* target;
  std::uint32_t width, height;
};

using MetalNativeRecorder = void (*)(const MetalNativeContext&, void*) noexcept;
// The last reference to state may be released on a Metal completion thread.
// Destruction must not block or touch main-thread-only UI.
[[nodiscard]] Result<NativePass::Handle> make_metal_native_pass(
    NativePassDescriptor desc, std::shared_ptr<void> state, MetalNativeRecorder record);

} // namespace cgpui
