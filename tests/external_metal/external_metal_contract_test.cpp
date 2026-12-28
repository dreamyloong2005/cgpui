#include "cgpui/renderer/external_metal.hpp"
#include "../../src/renderer/external_submission_internal.hpp"

#include <array>
#include <iostream>

namespace {
using namespace cgpui;
using detail::ExternalSubmission;

MetalExternalImage pending_image(const MetalImageRequest&, void*) noexcept { return {}; }

bool descriptors() {
  auto rejects = [](ExternalImageDescriptor desc, MetalImageProvider provider = pending_image) {
    const auto result = make_metal_external_image(desc, {}, provider);
    return !result && result.error().code == ErrorCode::invalid_argument;
  };
  if (!rejects({1,1}, nullptr) || !rejects({0,1}) || !rejects({1,0}) || !rejects({4097,1}) ||
      !rejects({1,4097}) || !rejects({2048,2049}) || !rejects({1,1,static_cast<ImageFormat>(999)})) return false;
  const auto pass = make_metal_external_image({4096,1024}, {}, pending_image);
  return pass && (*pass)->width == 4096 && (*pass)->height == 1024 && !(*pass)->expired() &&
         (*pass)->backend == RendererBackend::metal && ExternalSubmission::external(**pass);
}

// A null alias can still hold ownership; a non-null alias may have none.
template<class T>
auto aliases(const std::shared_ptr<T>& owner) {
  using Ref = std::shared_ptr<T>;
  return std::array{Ref{}, owner, Ref{owner, nullptr}, Ref{Ref{}, owner.get()}};
}

bool provider_state() {
  const auto states = aliases(std::shared_ptr<void>{std::make_shared<unsigned>()});
  for (unsigned i = 0; i < states.size(); ++i) {
    const auto pass = make_metal_external_image({1,1}, states[i], pending_image);
    if (bool(pass) != (i != 3) || (!pass && pass.error().code != ErrorCode::invalid_argument)) return false;
  }
  return true;
}

bool publications() {
  using enum ExternalImageStatus;
  const auto signal = std::make_shared<std::atomic_bool>(false);
  const auto signals = aliases(ExternalImageCompletion{signal});
  const auto leases = aliases(std::shared_ptr<void>{std::make_shared<unsigned>()});
  unsigned texture{}, event{}, cases = 0, accepted = 0;
  constexpr std::array<std::uint64_t, 4> values{0, 1, UINT64_MAX - 1, UINT64_MAX};
  // No SDK objects: even a valid event must not be dereferenced by waiting().
  for (auto status : {pending, closed, record, ready, static_cast<ExternalImageStatus>(255)})
    for (bool resource : {false, true})
      for (unsigned lease = 0; lease < leases.size(); ++lease)
        for (bool produce : {false, true})
          for (unsigned cpu = 0; cpu < signals.size(); ++cpu)
            for (bool point : {false, true})
              for (auto value : values) {
                MetalExternalImage image{.status = status, .texture = resource ? &texture : nullptr,
                    .lease = leases[lease], .completed = signals[cpu], .event = point ? &event : nullptr,
                    .value = value};
                if (produce) image.produce = [](void*, void*) noexcept {};
                const bool no_point = !point && !value;
                const bool owned = resource && lease == 1;
                const bool empty = (status == pending || status == closed) && !resource && !lease &&
                                   !produce && !cpu && no_point;
                const bool inline_write = status == record && owned && produce && !cpu && no_point;
                const bool atomic = status == ready && owned && !produce && cpu == 1 && no_point;
                const bool native = status == ready && owned && !produce && !cpu && point &&
                                    (value == 1 || value == UINT64_MAX - 1);
                const auto result = ExternalSubmission::validate(image);
                ++cases;
                if (bool(result) != (empty || inline_write || atomic || native) ||
                    (!result && result.error().code != ErrorCode::invalid_argument) ||
                    (result && ExternalSubmission::waiting(image) != atomic)) {
                  std::cerr << "Metal external declaration case " << cases << " failed\n";
                  return false;
                }
                if (result) ++accepted;
              }
  MetalExternalImage published{.status = ready, .texture = &texture, .lease = leases[1], .completed = signal};
  if (!ExternalSubmission::waiting(published)) return false;
  signal->store(true, std::memory_order_release);
  return cases == 2560 && accepted == 6 && !ExternalSubmission::waiting(published);
}
} // namespace

int main() { return descriptors() && provider_state() && publications() ? 0 : 1; }
