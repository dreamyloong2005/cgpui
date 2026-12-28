#pragma once

#include "cgpui/renderer/external_dx12.hpp"

struct ID3D12CommandQueue;

namespace cgpui {

#ifdef _WIN32
// Call inside the acquire callback only. Borrow one lazy DIRECT queue shared
// by this renderer's trusted producers for the current device generation.
// Never the UI queue. Returns nullptr on failure. Do not retain the request.
// Keep any queue reference in device-scoped state; serialize submissions
// between frames, guarantee independent progress and drain before teardown.
[[nodiscard]] ID3D12CommandQueue* dx12_producer_queue(const Dx12ImageRequest& request) noexcept;
#endif

} // namespace cgpui
