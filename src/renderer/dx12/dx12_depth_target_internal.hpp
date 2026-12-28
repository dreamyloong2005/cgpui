#pragma once

#include "dx12_texture_realization_internal.hpp"

namespace cgpui {

// G1 and S3 share only the physical attachments and the color transition.
// Caller owns pass identity, successful submission and retirement policy.
struct Dx12DepthTarget {
  Dx12NativeTexture color;
  Dx12Ptr<ID3D12Resource> depth;
  Dx12Ptr<ID3D12DescriptorHeap> rtv, dsv;
  UINT width = 0, height = 0;
  Color clear;
};

Result<void> dx12_allocate_depth_target(Dx12State&, Dx12DepthTarget&, UINT width, UINT height, Color clear);
void dx12_begin_depth_pass(ID3D12GraphicsCommandList&, const Dx12DepthTarget&);
void dx12_end_depth_pass(ID3D12GraphicsCommandList&, const Dx12DepthTarget&);

} // namespace cgpui
