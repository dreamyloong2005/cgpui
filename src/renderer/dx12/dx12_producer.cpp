#include "cgpui/renderer/dx12_producer.hpp"
#include "dx12_producer_internal.hpp"

namespace cgpui {

ID3D12CommandQueue* dx12_producer_queue(const Dx12ImageRequest& request) noexcept {
  const auto* producer = request.producer;
  if (!producer || !request.device || request.device != producer->device) return nullptr;
  auto& queue = producer->slot;
  if (!queue) {
    const D3D12_COMMAND_QUEUE_DESC desc{.Type = D3D12_COMMAND_LIST_TYPE_DIRECT};
    ID3D12CommandQueue* candidate = nullptr;
    if (FAILED(request.device->CreateCommandQueue(&desc, IID_PPV_ARGS(&candidate)))) return nullptr;
    queue.Attach(candidate);
  }
  return queue.Get();
}

} // namespace cgpui
