#include "../../src/renderer/external_submission_internal.hpp"
#include "../../src/renderer/native_submission_internal.hpp"

#include <array>

namespace {
using namespace cgpui;
using detail::ExternalSubmission;
using detail::NativeSubmission;
using Owner = std::shared_ptr<detail::NativeDevice>;
constexpr auto vk = RendererBackend::vulkan;

struct Provider {
  unsigned calls{}, misses{}, hits{};
  std::weak_ptr<void> latest;
};

VulkanExternalImage poll(const VulkanImageRequest& request, void* data) noexcept {
  auto& source = *static_cast<Provider*>(data);
  ++source.calls;
  if (!request.cache || !request.device || request.width != 11 || request.height != 7) return {};
  auto& cache = *request.cache;
  if (!cache) {
    try {
      cache = std::make_shared<unsigned>(++source.misses);
    } catch (...) {
      return {};
    }
    source.latest = cache;
  } else {
    if (source.latest.lock() != cache) return {}; // Never borrow another pass's entry.
    ++source.hits;
  }
  return {.status = ExternalImageStatus::record, .device = request.device,
          .image = reinterpret_cast<std::uintptr_t>(cache.get()),
          .width = request.width, .height = request.height, .format = 37,
          .lease = cache, .produce = [](VkCommandBuffer_T*, void*) noexcept {}};
}

NativePass::Handle make(const std::shared_ptr<Provider>& provider) {
  return make_vulkan_external_image({11,7}, provider, poll).value();
}
} // namespace

int main() {
  auto left = std::make_shared<Provider>(), right = std::make_shared<Provider>();
  const auto a = make(left), b = make(right);
  if (!ExternalSubmission::external(*a) || a->backend != vk) return 1;
  // A caller cannot supply its own slot to revive an unbound/retired pass.
  std::uintptr_t token{};
  std::shared_ptr<void> injected;
  const VulkanImageRequest request{.device = reinterpret_cast<VkDevice_T*>(&token),
                                    .width = 11, .height = 7, .cache = &injected};
  auto acquire = [&](const auto& pass) { return ExternalSubmission::acquire(*pass, request); };
  auto closed = [&](const auto& pass) {
    const auto image = acquire(pass);
    return image.status == ExternalImageStatus::closed && ExternalSubmission::validate(image, request);
  };
  auto usable = [&](const auto& pass) {
    const auto image = acquire(pass);
    return image.status == ExternalImageStatus::record && ExternalSubmission::validate(image, request);
  };
  Owner device, other;
  if (!closed(a) || left->calls || injected) return 2;
  if (!NativeSubmission::bind(std::array{a,a,b}, vk, device) || !usable(a) || !usable(b) || injected) return 3;
  const auto first = left->latest, second = right->latest;
  if (first.expired() || second.expired() || first.lock() == second.lock()) return 4;
  device->commit();
  // A staged clear and a staged replacement must both roll back. The
  // successful submission path also runs discard at scope exit.
  device->discard();
  device->slot(*a)->reset();
  *device->slot(*b) = std::make_shared<unsigned>(42);
  std::weak_ptr<void> rejected = *device->slot(*b);
  device->discard();
  if (!rejected.expired() || first.expired() || second.expired()) return 17;
  if (!NativeSubmission::bind(std::array{b,a}, vk, device) || !usable(b) || !usable(a) ||
      first.expired() || second.expired() || left->hits != 1 || right->hits != 1) return 5;
  device->commit();

  // Reject another live device before changing either device's cache.
  auto third = std::make_shared<Provider>();
  const auto c = make(third);
  if (!NativeSubmission::bind(std::array{c}, vk, other) || !usable(c)) return 6;
  other->commit();
  auto foreign = NativeSubmission::bind(std::array{c,a}, vk, other);
  if (foreign || foreign.error().code != ErrorCode::invalid_argument ||
      first.expired() || second.expired() || third->latest.expired() || !usable(c) || !third->hits) return 7;

  // A hidden pass loses its slot, not its affinity to the live device.
  if (!NativeSubmission::bind(std::array{a}, vk, device) || !second.expired() || first.expired() ||
      b->expired() || !closed(b) || right->calls != 2 || !usable(a)) return 8;
  device->commit();
  if (!NativeSubmission::bind(std::array{b,a}, vk, device) || !usable(b) || right->misses != 2) return 9;
  auto submitted = acquire(b);
  if (!submitted.lease || submitted.lease != right->latest.lock()) return 10;
  device->commit();
  device->prepare({}); // Empty visible frame, as in the renderer.
  if (!first.expired() || right->latest.expired() || !closed(a) || !closed(b) ||
      left->calls != 3 || right->calls != 4) return 11;
  submitted = {};
  if (!right->latest.expired()) return 12;

  if (!NativeSubmission::bind(std::array{a,b}, vk, device) || !usable(a) || !usable(b) ||
      left->misses != 2 || right->misses != 3) return 13;
  device.reset();
  if (!a->expired() || !b->expired() || !left->latest.expired() || !right->latest.expired() ||
      c->expired() || third->latest.expired()) return 14;
  if (NativeSubmission::bind(std::array{a}, vk, device) || device ||
      NativeSubmission::bind(std::array{b}, vk, other) || !closed(a) || !closed(b) ||
      left->calls != 4 || right->calls != 5 || injected) return 15;
  other.reset();
  if (!third->latest.expired() || !closed(c) || third->calls != 2) return 16;
  return 0;
}
