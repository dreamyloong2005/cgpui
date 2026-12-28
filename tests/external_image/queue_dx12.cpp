#include "queue_writer.hpp"

#ifdef _WIN32
#include "queue_dx12_selection.hpp"

#include <cstdio>
#include <cstdlib>
#include <utility>

namespace lab::external {
namespace {
using Microsoft::WRL::ComPtr;

class Dx12Writer final : public Writer {
 public:
  bool record(const cgpui::Dx12ImageRequest& request, const cgpui::Dx12ExternalImage& image,
              bool fresh, unsigned ordinal) noexcept {
    auto& device = *request.device;
    constexpr auto type = D3D12_COMMAND_LIST_TYPE_DIRECT;
    if (!select_queue(request, fresh, ordinal, queue_) ||
        FAILED(device.CreateFence(0, D3D12_FENCE_FLAG_NONE, IID_PPV_ARGS(&gate_))) ||
        FAILED(device.CreateFence(0, D3D12_FENCE_FLAG_NONE, IID_PPV_ARGS(&done_))) ||
        FAILED(device.CreateCommandAllocator(type, IID_PPV_ARGS(&allocator_))) ||
        FAILED(device.CreateCommandList(0, type, allocator_.Get(), nullptr, IID_PPV_ARGS(&commands_))))
      return false;
    // The UI may discard every reference to an unfinished publication.
    lease_ = image.lease;
    image.produce(commands_.Get(), lease_.get());
    return SUCCEEDED(commands_->Close());
  }

  bool submit() noexcept override {
    if (submitted_ || FAILED(queue_->Wait(gate_.Get(), 1))) return false;
    submitted_ = true;
    ID3D12CommandList* lists[]{commands_.Get()};
    queue_->ExecuteCommandLists(1, lists);
    if (SUCCEEDED(queue_->Signal(done_.Get(), 1))) return true;
    // Execute has no failure result. Try to fence that work for cleanup
    // only; even if it drains, this submission must fail the probe.
    if (!opened_.test()) unblock();
    if (FAILED(queue_->Signal(done_.Get(), 1)) || !finish()) unconfirmed();
    return false;
  }

  bool pending() const noexcept override {
    return submitted_ && gate_->GetCompletedValue() == 0 && done_->GetCompletedValue() == 0;
  }

  ID3D12Fence* completion() const noexcept { return done_.Get(); }

  bool unblock() noexcept override {
    // Independent CPU signal: the watchdog may get here before queue Wait.
    return !opened_.test_and_set() && SUCCEEDED(gate_->Signal(1));
  }

  bool finish() noexcept override {
    if (!submitted_) return false;
    if (retired_) return true;
    const auto deadline = GetTickCount64() + 10000;
    while (done_->GetCompletedValue() == 0 && GetTickCount64() < deadline) Sleep(1);
    // UINT64_MAX indicates removal, not a completed texture upload.
    if (done_->GetCompletedValue() != 1) return false;
    // The consumer's publication still owns this writer, including the
    // texture and its completion fence, after the upload has retired.
    retired_ = true;
    return true;
  }

  ~Dx12Writer() override {
    if (!submitted_ || retired_) return;
    if (!opened_.test()) unblock();
    if (!finish()) unconfirmed();
  }

 private:
  [[noreturn]] static void unconfirmed() noexcept {
    std::fputs("Independent DX12 upload retirement unconfirmed; stopping probe\n", stderr);
    std::abort(); // Never unwind through resources that may still be in use.
  }

  std::shared_ptr<void> lease_;
  ComPtr<ID3D12CommandQueue> queue_;
  ComPtr<ID3D12Fence> gate_, done_;
  ComPtr<ID3D12CommandAllocator> allocator_;
  ComPtr<ID3D12GraphicsCommandList> commands_;
  std::atomic_flag opened_{};
  bool submitted_ = false, retired_ = false;
};
} // namespace

std::shared_ptr<Writer> queue_dx12(const cgpui::Dx12ImageRequest& request, Source& source,
                                   cgpui::Dx12ExternalImage& image, bool fresh, unsigned ordinal) noexcept {
  try {
    auto record = acquire_dx12(request, &source);
    if (record.status != cgpui::ExternalImageStatus::record || !record.produce || !record.lease) return {};
    auto writer = std::make_shared<Dx12Writer>();
    if (!writer->record(request, record, fresh, ordinal)) return {};
    record.status = cgpui::ExternalImageStatus::ready;
    record.produce = nullptr;
    record.fence = writer->completion();
    record.value = 1;
    record.lease = writer;
    image = std::move(record);
    return writer;
  } catch (...) {
    return {};
  }
}

} // namespace lab::external
#endif
