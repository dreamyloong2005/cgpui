#pragma once

#include "dx12_native_internal.hpp"

namespace cgpui {

// Stack view for one acquisition batch. No UI queue or renderer handle.
struct Dx12Producer {
  ID3D12Device* device;
  Dx12Ptr<ID3D12CommandQueue>& slot;
};

} // namespace cgpui
