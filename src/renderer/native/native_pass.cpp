#include "native_factory_internal.hpp"

#include <utility>

#ifdef __APPLE__
#include <TargetConditionals.h>
#endif

namespace cgpui {

Result<void> NativePass::support(RendererBackend backend) {
#ifdef _WIN32
  if (backend == RendererBackend::dx12) return {};
#endif
#if defined(_WIN32) || (defined(__linux__) && !defined(__ANDROID__))
  if (backend == RendererBackend::vulkan) return {};
#endif
#if defined(__APPLE__) && TARGET_OS_OSX
  if (backend == RendererBackend::metal) return {};
#endif
  return std::unexpected(Error{ErrorCode::unsupported_platform, "S6 inline recording requires DX12, Vulkan or macOS Metal"});
}

NativePass::NativePass(NativePassDescriptor desc, RendererBackend target, std::unique_ptr<State> state)
    : width(desc.width), height(desc.height), backend(target), state_(std::move(state)) {}

NativePass::~NativePass() = default;

bool NativePass::expired() const {
  const std::scoped_lock lock(state_->mutex);
  return state_->bound && state_->device.expired();
}

Result<NativePass::Handle> detail::NativeFactory::make(
    NativePassDescriptor desc, std::shared_ptr<void> payload, NativeRecorder recorder) {
  if (!std::visit([](auto fn) { return fn != nullptr; }, recorder))
    return std::unexpected(Error{ErrorCode::invalid_argument, "native pass requires a recorder"});
  // Aliasing an empty shared_ptr can leave get() non-null without retaining any state.
  if (payload && payload.use_count() == 0)
    return std::unexpected(Error{ErrorCode::invalid_argument, "native callback state requires shared ownership"});
  if (!desc.width || !desc.height || desc.width > 4096 || desc.height > 4096 ||
      std::uint64_t{desc.width} * desc.height > max_native_pixels)
    return std::unexpected(Error{ErrorCode::invalid_argument, "native pass extent exceeds limits"});
  if (desc.format != ImageFormat::rgba8_unorm || desc.sync != NativeSync::inline_graphics)
    return std::unexpected(Error{ErrorCode::invalid_argument, "native pass requires inline graphics and RGBA8 UNORM"});
  auto backend = RendererBackend::vulkan;
  if (std::holds_alternative<MetalNativeRecorder>(recorder) || std::holds_alternative<MetalImageProvider>(recorder))
    backend = RendererBackend::metal;
  else if (std::holds_alternative<Dx12NativeRecorder>(recorder) || std::holds_alternative<Dx12ImageProvider>(recorder))
    backend = RendererBackend::dx12;
  auto state = std::make_unique<NativePass::State>();
  state->payload = std::move(payload);
  state->recorder = recorder;
  return NativePass::Handle(new NativePass(desc, backend, std::move(state)));
}

} // namespace cgpui
