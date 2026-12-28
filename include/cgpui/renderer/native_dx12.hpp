#pragma once

#include "cgpui/renderer/native_pass.hpp"

struct ID3D12Device;
struct ID3D12GraphicsCommandList;
struct ID3D12Resource;

namespace cgpui {

// Borrowed only during recording. The RGBA8 target is cleared, bound and
// in RENDER_TARGET state. Leave it there. Do not close/reset the list,
// submit, retain handles, release framework objects or re-enter CGPUI.
struct Dx12NativeContext {
  ID3D12Device* device;
  ID3D12GraphicsCommandList* commands;
  ID3D12Resource* target;
  std::uintptr_t rtv; // D3D12_CPU_DESCRIPTOR_HANDLE::ptr
  std::uint32_t width, height;
};

using Dx12NativeRecorder = void (*)(const Dx12NativeContext&, void*) noexcept;
[[nodiscard]] Result<NativePass::Handle> make_dx12_native_pass(
    NativePassDescriptor desc, std::shared_ptr<void> state, Dx12NativeRecorder record);

} // namespace cgpui
