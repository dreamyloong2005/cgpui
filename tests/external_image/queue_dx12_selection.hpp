#pragma once

#include "cgpui/renderer/dx12_producer.hpp"

#ifndef NOMINMAX
#define NOMINMAX
#endif
#include <windows.h>
#include <d3d12.h>
#include <wrl/client.h>

namespace lab::external {
bool select_queue(const cgpui::Dx12ImageRequest& request, bool fresh, unsigned ordinal,
                  Microsoft::WRL::ComPtr<ID3D12CommandQueue>& queue) noexcept;
} // namespace lab::external
