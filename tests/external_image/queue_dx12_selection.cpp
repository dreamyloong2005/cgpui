#include "queue_dx12_selection.hpp"

namespace lab::external {

bool select_queue(const cgpui::Dx12ImageRequest& request, bool fresh, unsigned ordinal,
                  Microsoft::WRL::ComPtr<ID3D12CommandQueue>& queue) noexcept {
  if (fresh) {
    const D3D12_COMMAND_QUEUE_DESC desc{.Type = D3D12_COMMAND_LIST_TYPE_DIRECT};
    if (FAILED(request.device->CreateCommandQueue(&desc, IID_PPV_ARGS(&queue)))) return false;
  } else {
    queue = dx12_producer_queue(request);
    if (!queue || queue.Get() != dx12_producer_queue(request)) return false;
  }
  if (queue->GetDesc().Type != D3D12_COMMAND_LIST_TYPE_DIRECT) return false;
  if (!ordinal) return true;
  // A pointer address can be recycled. Prove that the previous cycle's
  // data actually survived Dock hiding, without keeping a reference.
  constexpr GUID key{0x570aa540, 0x1497, 0x4932, {0x94,0x7a,0xf4,0x32,0x63,0xc0,0x37,0x79}};
  unsigned previous{};
  UINT size = sizeof(previous);
  const auto result = queue->GetPrivateData(key, &size, &previous);
  if (fresh && result != DXGI_ERROR_NOT_FOUND) return false;
  if (!fresh && ordinal > 1 && (FAILED(result) || size != sizeof(previous) || previous != ordinal - 1))
    return false;
  return SUCCEEDED(queue->SetPrivateData(key, sizeof(ordinal), &ordinal));
}

} // namespace lab::external
