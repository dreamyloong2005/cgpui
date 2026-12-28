#include "queue_channel.hpp"

#include <chrono>
#include <type_traits>

namespace lab::external {
using namespace cgpui;

// The watchdog bounds a bad UI wait; early release fails pending()/open().
bool Gate::start() {
  if (!writer || watchdog.joinable()) return false;
  watchdog = std::thread([this] {
    if (!stop.try_acquire_for(std::chrono::seconds(8))) writer->unblock();
  });
  return writer->submit() && writer->pending();
}

bool Gate::open() {
  return writer && writer->pending() && writer->unblock() && writer->finish();
}

Gate::~Gate() {
  if (watchdog.joinable()) {
    stop.release();
    watchdog.join();
  }
}

namespace {
template<class Image> struct Publication : Gate {
  Image image;
};

template<class Image, class Request, auto prepare>
Image poll(const Request& request, void* payload) noexcept {
  auto& channel = *static_cast<Channel*>(payload);
  ++channel.source.counts->polls;
  auto packet = std::static_pointer_cast<Publication<Image>>(channel.gate.lock());
  if (!packet) {
    try {
      packet = std::make_shared<Publication<Image>>();
#ifdef _WIN32
      if constexpr (std::is_same_v<Image, Dx12ExternalImage>)
        packet->writer = prepare(request, channel.source, packet->image, channel.fresh_dx12_queue,
                                 channel.source.counts->created.load() + 1);
      else
#endif
        packet->writer = prepare(request, channel.source, packet->image);
      if (!packet->writer) return {};
      *request.cache = packet;
      channel.gate = packet;
      channel.lease = packet->writer;
    } catch (...) {
      ++channel.source.counts->errors;
      return {};
    }
  }
  if (channel.handoff) request.cache->reset();
  return packet->image;
}

} // namespace

NativePass::Handle attach(RendererBackend backend, const std::shared_ptr<Channel>& channel) {
#ifdef _WIN32
  if (backend == RendererBackend::dx12)
    return make_dx12_external_image({32,24}, channel,
        poll<Dx12ExternalImage, Dx12ImageRequest, queue_dx12>).value_or(nullptr);
#endif
#if defined(_WIN32) || (defined(__linux__) && !defined(__ANDROID__))
  if (backend == RendererBackend::vulkan)
    return make_vulkan_external_image({32,24}, channel,
        poll<VulkanExternalImage, VulkanImageRequest, queue_vulkan>).value_or(nullptr);
#endif
#if defined(CGPUI_EXTERNAL_METAL_PROBE)
  if (backend == RendererBackend::metal)
    return make_metal_external_image({32,24}, channel,
        poll<MetalExternalImage, MetalImageRequest, queue_metal>).value_or(nullptr);
#endif
  return {};
}

} // namespace lab::external
