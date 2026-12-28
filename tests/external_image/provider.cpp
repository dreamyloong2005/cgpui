#include "provider.hpp"

#include <utility>

namespace lab::external {
namespace {
using namespace cgpui;

// The pass outlives the source when the producer window exits. A cache
// containing image leases must not be owned by either long-lived object.
using Link = std::weak_ptr<Source>;
template<class Image, class Request, auto load>
Image poll_image(const Request& request, void* payload) noexcept {
  auto source = static_cast<Link*>(payload)->lock();
  if (!source) {
    request.cache->reset();
    return {.status = ExternalImageStatus::closed};
  }
  auto& counts = *source->counts;
  ++counts.polls;
  if (source->reuse) {
    const auto image = std::static_pointer_cast<Image>(source->saved.lock());
    if (!image) {
      ++counts.errors;
      return {};
    }
    return *image;
  }
  request.cache->reset();
  auto image = load(request, source.get());
  if (image.status != ExternalImageStatus::record) return image;
  const auto fault = source->poll().fault;
  if (fault == Fault::sync) image.produce = nullptr;
  if (fault == Fault::lease) image.lease = {image.lease, nullptr};
  if (std::exchange(source->save_next, false)) {
    try {
      auto publication = std::make_shared<Image>(image);
      publication->status = ExternalImageStatus::ready;
      publication->produce = nullptr;
      publication->completed = source->completion = std::make_shared<std::atomic_bool>(false);
      source->saved = publication;
      *request.cache = std::move(publication);
    } catch (...) {
      ++counts.errors;
      return {};
    }
  }
  return image;
}
} // namespace

NativePass::Handle stream(RendererBackend backend, const std::shared_ptr<Source>& source, unsigned width) {
  auto state = std::make_shared<Link>(source);
#ifdef _WIN32
  if (backend == RendererBackend::dx12)
    return make_dx12_external_image({width,24}, state,
        poll_image<Dx12ExternalImage, Dx12ImageRequest, acquire_dx12>).value_or(nullptr);
#endif
#if defined(_WIN32) || (defined(__linux__) && !defined(__ANDROID__))
  if (backend == RendererBackend::vulkan)
    return make_vulkan_external_image({width,24}, state,
        poll_image<VulkanExternalImage, VulkanImageRequest, acquire_vulkan>).value_or(nullptr);
#endif
#if defined(CGPUI_EXTERNAL_METAL_PROBE)
  if (backend == RendererBackend::metal)
    return make_metal_external_image({width,24}, state,
        poll_image<MetalExternalImage, MetalImageRequest, acquire_metal>).value_or(nullptr);
#endif
  return {};
}

Packet Source::poll() const noexcept {
#if defined(__cpp_lib_atomic_shared_ptr)
  auto value = mailbox.load(std::memory_order_acquire);
#else
  const std::scoped_lock guard(lock);
  const auto& value = mailbox;
#endif
  return value ? *value : Packet{};
}

void Source::post(std::shared_ptr<const Packet> packet) {
#if defined(__cpp_lib_atomic_shared_ptr)
  mailbox.store(std::move(packet), std::memory_order_release);
#else
  const std::scoped_lock guard(lock);
  mailbox.swap(packet); // Release the old frame only after unlocking.
#endif
}

void Source::publish(unsigned width, unsigned height, unsigned number, Fault fault) {
  // Encode the frame number in eight vertical bars. The green rows and
  // varying blue edge expose transposition, row-pitch and stale-frame bugs.
  if (fault == Fault::size) ++width;
  auto frame = std::make_shared<Frame>(Frame{width, height, number});
  frame->pixels.reserve(width * height * 4);
  for (unsigned y = 0; y < height; ++y) {
    for (unsigned x = 0; x < width; ++x) {
      frame->pixels.push_back(((number >> (x * 8 / width)) & 1) * 255);
      frame->pixels.push_back(y % 5 == 0 ? 255 : 0);
      frame->pixels.push_back(x + y < number % 16 ? 255 : 0);
      frame->pixels.push_back(255);
    }
  }
  post(std::make_shared<Packet>(Packet{ExternalImageStatus::record, std::move(frame), fault}));
}

void Source::hide() { post({}); }
void Source::close() { post(std::make_shared<Packet>(Packet{ExternalImageStatus::closed})); }
} // namespace lab::external
