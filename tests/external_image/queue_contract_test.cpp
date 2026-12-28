#include "../../src/renderer/external_submission_internal.hpp"
#include "cgpui/renderer/dx12_producer.hpp"

#include <cstdint>

namespace {
using namespace cgpui;
using detail::ExternalSubmission;

bool rejected(const Result<void>& result) {
  return !result && result.error().code == ErrorCode::invalid_argument;
}

template<class Image, class Handle, class Validate>
bool contract(Image recording, Handle Image::*field, Handle handle, Validate validate) {
  using enum ExternalImageStatus;
  if (!validate(recording)) return false;
  auto native = recording;
  native.status = ready;
  native.produce = nullptr;
  native.*field = handle;
  native.value = 1;
  // No CPU signal to dereference. Only the backend may inspect a real
  // fence/timeline; false here is not permission to sample the image.
  if (!validate(native) || ExternalSubmission::waiting(native)) return false;
  auto image = native;
  image.value = UINT64_MAX - 1;
  if (!validate(image)) return false;
  image.value = UINT64_MAX;
  if (!rejected(validate(image))) return false;

  auto signal = std::make_shared<std::atomic_bool>(false);
  for (bool with_handle : {false, true}) {
    for (bool with_value : {false, true}) {
      auto set = [&](Image& candidate) {
        candidate.*field = with_handle ? handle : Handle{};
        candidate.value = with_value ? 1 : 0;
      };
      image = native;
      set(image);
      if (!(with_handle && with_value) && !rejected(validate(image))) return false;
      image.completed = signal;
      if (with_handle || with_value) {
        if (!rejected(validate(image))) return false;
      } else {
        if (!validate(image) || !ExternalSubmission::waiting(image)) return false;
        signal->store(true, std::memory_order_release);
        if (ExternalSubmission::waiting(image)) return false;
        continue;
      }
      for (auto status : {pending, closed, record}) {
        Image other = status == record ? recording : Image{.status = status};
        set(other);
        if (!rejected(validate(other))) return false;
      }
    }
  }
  image = native;
  image.produce = recording.produce;
  if (!rejected(validate(image))) return false;
  // Control block and stored pointer must both be absent for the CPU
  // signal, and both present for the resource lease.
  image = native;
  image.completed = ExternalImageCompletion{signal, nullptr};
  if (!rejected(validate(image))) return false;
  image.completed = ExternalImageCompletion{ExternalImageCompletion{}, signal.get()};
  if (!rejected(validate(image))) return false;
  image = native;
  image.lease.reset();
  if (!rejected(validate(image))) return false;
  image.lease = std::shared_ptr<void>{native.lease, nullptr};
  if (!rejected(validate(image))) return false;
  image.lease = std::shared_ptr<void>{std::shared_ptr<void>{}, native.lease.get()};
  return rejected(validate(image));
}
} // namespace

int main() {
  // Opaque tokens only; both contracts are independent of the host SDK.
  std::uintptr_t tokens[3]{};
#ifdef _WIN32
  if (dx12_producer_queue({}) ||
      dx12_producer_queue({.device = reinterpret_cast<ID3D12Device*>(&tokens[0])})) return 8;
#endif
  VulkanImageRequest request{.device = reinterpret_cast<VkDevice_T*>(&tokens[0]), .width = 3, .height = 5};
  VulkanExternalImage vk{.status = ExternalImageStatus::record, .device = request.device, .image = 21,
      .width = 3, .height = 5, .format = 37, .lease = std::make_shared<int>(1),
      .produce = [](VkCommandBuffer_T*, void*) noexcept {}};
  auto validate = [&](const auto& image) { return ExternalSubmission::validate(image, request); };
  if (request.producer_family != UINT32_MAX || !validate(vk)) return 1;
  request.producer_family = 0;
  if (!contract(vk, &VulkanExternalImage::timeline, std::uint64_t{17}, validate)) return 2;
  vk.status = ExternalImageStatus::ready;
  vk.produce = nullptr;
  vk.timeline = 17;
  vk.value = 2;
  request.producer_family = UINT32_MAX;
  if (!rejected(validate(vk))) return 3;
  request.producer_family = 3;
  if (!validate(vk)) return 4;
  vk.image = 0;
  if (!rejected(validate(vk))) return 5;

  Dx12ExternalImage dx{.status = ExternalImageStatus::record,
      .texture = reinterpret_cast<ID3D12Resource*>(&tokens[1]), .lease = std::make_shared<int>(2),
      .produce = [](ID3D12GraphicsCommandList*, void*) noexcept {}};
  auto* fence = reinterpret_cast<ID3D12Fence*>(&tokens[2]);
  if (!contract(dx, &Dx12ExternalImage::fence, fence,
                [](const auto& image) { return ExternalSubmission::validate(image); })) return 6;
  dx.status = ExternalImageStatus::ready;
  dx.produce = nullptr;
  dx.texture = nullptr;
  dx.fence = fence;
  dx.value = 2;
  return rejected(ExternalSubmission::validate(dx)) ? 0 : 7;
}
