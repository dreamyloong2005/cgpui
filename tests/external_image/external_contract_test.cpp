#include "../../src/renderer/external_submission_internal.hpp"

#include <cstdint>

namespace {
using namespace cgpui;
using detail::ExternalSubmission;

template<class Image, class Validate>
bool contract(Image recording, Validate validate) {
  using enum ExternalImageStatus;
  auto signal = std::make_shared<std::atomic_bool>(false);
  auto rejects = [&](const Image& image) {
    const auto result = validate(image);
    return !result && result.error().code == ErrorCode::invalid_argument;
  };
  // An alias may have a non-null address but no control block, or the
  // reverse. Neither form is a usable lease or completion signal.
  const auto owner = recording.lease;
  const std::shared_ptr<void> borrowed{std::shared_ptr<void>{}, owner.get()};
  const std::shared_ptr<void> hidden{owner, nullptr};
  const ExternalImageCompletion borrowed_signal{ExternalImageCompletion{}, signal.get()};
  const ExternalImageCompletion hidden_signal{signal, nullptr};
  for (auto status : {pending, closed}) {
    const Image empty{.status = status};
    if (!validate(empty) || ExternalSubmission::waiting(empty)) return false;
    auto image = empty;
    image.produce = recording.produce;
    if (!rejects(image)) return false;
    image = empty;
    image.lease = hidden;
    if (!rejects(image)) return false;
    image.lease = borrowed;
    if (!rejects(image)) return false;
    image = empty;
    image.completed = hidden_signal;
    if (!rejects(image)) return false;
    image.completed = signal;
    if (!rejects(image)) return false;
    image = recording;
    image.status = status;
    image.produce = nullptr;
    image.lease.reset();
    if (!rejects(image)) return false;
  }
  if (!validate(recording) || ExternalSubmission::waiting(recording)) return false;
  auto invalid = recording;
  invalid.status = static_cast<ExternalImageStatus>(255);
  if (!rejects(invalid)) return false;
  invalid = recording;
  invalid.produce = nullptr;
  if (!rejects(invalid)) return false;
  invalid = recording;
  invalid.completed = hidden_signal;
  if (!rejects(invalid)) return false;
  invalid.completed = signal;
  if (!rejects(invalid)) return false;
  invalid.status = ready; // Both synchronization modes supplied.
  if (!rejects(invalid)) return false;
  invalid.produce = nullptr;
  invalid.completed.reset();
  if (!rejects(invalid)) return false;
  invalid.completed = borrowed_signal;
  if (!rejects(invalid)) return false;
  invalid.completed = hidden_signal;
  if (!rejects(invalid)) return false;
  auto published = invalid;
  published.completed = signal;
  if (!validate(published) || !ExternalSubmission::waiting(published)) return false;
  signal->store(true, std::memory_order_release);
  if (!validate(published) || ExternalSubmission::waiting(published)) return false;
  for (auto image : {recording, published}) {
    image.lease.reset();
    if (!rejects(image)) return false;
    image.lease = borrowed;
    if (!rejects(image)) return false;
    image.lease = hidden;
    if (!rejects(image)) return false;
  }
  return true;
}
} // namespace

int main() {
  // Opaque identity tokens only. No loader, window or graphics device.
  std::uintptr_t tokens[3]{};
  const VulkanImageRequest request{.device = reinterpret_cast<VkDevice_T*>(&tokens[0]), .width = 19, .height = 7};
  const VulkanExternalImage vk{
      .status = ExternalImageStatus::record, .device = request.device, .image = 21,
      .width = request.width, .height = request.height, .format = 37,
      .lease = std::make_shared<int>(1), .produce = [](VkCommandBuffer_T*, void*) noexcept {}};
  auto validate = [&](const auto& image) { return ExternalSubmission::validate(image, request); };
  if (!contract(vk, validate)) return 1;
  auto rejects = [&](auto mutate) {
    auto image = vk;
    mutate(image);
    const auto result = validate(image);
    return !result && result.error().code == ErrorCode::invalid_argument;
  };
  if (!rejects([](auto& i) { i.image = 0; }) || !rejects([](auto& i) { i.format = 44; }) ||
      !rejects([](auto& i) { ++i.width; }) || !rejects([](auto& i) { --i.height; }) ||
      !rejects([](auto& i) { i.device = nullptr; }) ||
      !rejects([&](auto& i) { i.device = reinterpret_cast<VkDevice_T*>(&tokens[1]); })) return 2;
  if (validate(VulkanExternalImage{.device = request.device}) || validate(VulkanExternalImage{.image = 1}) ||
      validate(VulkanExternalImage{.width = 1}) || validate(VulkanExternalImage{.height = 1}) ||
      validate(VulkanExternalImage{.format = 37})) return 3;
  auto provider = [](const VulkanImageRequest&, void*) noexcept { return VulkanExternalImage{}; };
  if (make_vulkan_external_image({2,3}, {}, nullptr) || make_vulkan_external_image({0,3}, {}, provider) ||
      make_vulkan_external_image({2048,2049}, {}, provider) ||
      make_vulkan_external_image({2,3,static_cast<ImageFormat>(999)}, {}, provider)) return 4;
#ifdef _WIN32
  const Dx12ExternalImage dx{
      .status = ExternalImageStatus::record, .texture = reinterpret_cast<ID3D12Resource*>(&tokens[2]),
      .lease = std::make_shared<int>(2), .produce = [](ID3D12GraphicsCommandList*, void*) noexcept {}};
  if (!contract(dx, [](const auto& image) { return ExternalSubmission::validate(image); })) return 5;
  auto missing = dx;
  missing.texture = nullptr;
  if (ExternalSubmission::validate(missing)) return 6;
  auto acquire = [](const Dx12ImageRequest&, void*) noexcept { return Dx12ExternalImage{}; };
  auto pass = make_dx12_external_image({2,3}, {}, acquire);
  if (!pass || (*pass)->backend != RendererBackend::dx12 || !ExternalSubmission::external(**pass) ||
      make_dx12_external_image({2,3}, {}, nullptr) || make_dx12_external_image({2,0}, {}, acquire)) return 7;
#endif
  return 0;
}
