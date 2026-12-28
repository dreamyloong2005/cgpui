#include "cgpui/renderer/native_metal.hpp"
#include "../../src/renderer/external_submission_internal.hpp"
#include "../../src/renderer/native_submission_internal.hpp"

#include <array>
#include <memory>

namespace {
using namespace cgpui;
using detail::NativeSubmission;
using Owner = std::shared_ptr<detail::NativeDevice>;
constexpr auto metal = RendererBackend::metal;

// Identity sentinels only: no SDK object is created or dereferenced.
struct Payload {
  unsigned calls = 0;
  MetalNativeContext last{};
};

void record(const MetalNativeContext& context, void* state) noexcept {
  auto& payload = *static_cast<Payload*>(state);
  ++payload.calls;
  payload.last = context;
}

bool rejects(NativePassDescriptor desc, MetalNativeRecorder callback = record) {
  const auto pass = make_metal_native_pass(desc, {}, callback);
  return !pass && pass.error().code == ErrorCode::invalid_argument;
}

NativePass::Handle make(const std::shared_ptr<Payload>& state) {
  return make_metal_native_pass({17,13}, state, record).value();
}

bool owns_arguments() {
  auto owner = std::make_shared<std::array<Payload, 2>>();
  const std::weak_ptr<std::array<Payload, 2>> weak = owner;
  auto* item = &owner->back();
  const auto rejected = make_metal_native_pass({17,13}, {std::shared_ptr<void>{}, item}, record);
  if (rejected || rejected.error().code != ErrorCode::invalid_argument) return false;
  const auto pass = make({owner, item});
  owner.reset();
  if (weak.expired()) return false;
  const auto fresh = make(std::make_shared<Payload>());
  const NativePass::Handle borrowed{NativePass::Handle{}, pass.get()};
  Owner first, second;
  const auto bad = NativeSubmission::bind(std::array{fresh, borrowed}, metal, first);
  if (bad || bad.error().code != ErrorCode::invalid_argument || first ||
      !NativeSubmission::bind(std::array{fresh, pass}, metal, second) || item->calls) return false;
  NativeSubmission::record(*pass, MetalNativeContext{});
  return item->calls == 1;
}
} // namespace

int main() {
  if (!owns_arguments()) return 11;
  if (!rejects({1,1}, nullptr) || !rejects({0,1}) || !rejects({1,0}) || !rejects({4097,1}) ||
      !rejects({1,4097}) || !rejects({2048,2049}) || !rejects({1,1,static_cast<ImageFormat>(999)}) ||
      !rejects({.width = 1, .height = 1, .sync = NativeSync::external_wait})) return 1;
  auto state = std::make_shared<Payload>();
  std::weak_ptr<Payload> weak = state;
  auto pass = make(state);
  state.reset();
  if (pass->backend != metal || pass->width != 17 || pass->height != 13 || pass->expired() ||
      detail::ExternalSubmission::external(*pass) || weak.expired()) return 2;
  Owner first, second;
  for (auto foreign : {RendererBackend::vulkan, RendererBackend::dx12, RendererBackend::unknown}) {
    const auto mismatch = NativeSubmission::bind(std::array{pass}, foreign, first);
    if (mismatch || mismatch.error().code != ErrorCode::unsupported_platform || first) return 3;
  }
  if (!NativeSubmission::bind(std::array{pass,pass}, metal, first) || !first || weak.lock()->calls) return 4;
  // The same address under another control block is not the bound device.
  {
    Owner alias(first.get(), [](detail::NativeDevice*) {});
    if (NativeSubmission::bind(std::array{pass}, metal, alias)) return 5;
  }
  auto other = make(std::make_shared<Payload>()), fresh = make(std::make_shared<Payload>());
  if (!NativeSubmission::bind(std::array{other}, metal, second) ||
      NativeSubmission::bind(std::array{fresh,other}, metal, first) ||
      !NativeSubmission::bind(std::array{other,fresh}, metal, second)) return 6;
  std::array<int, 3> ids{};
  NativeSubmission::record(*pass, MetalNativeContext{&ids[0], &ids[1], &ids[2], pass->width, pass->height});
  const auto seen = weak.lock()->last;
  if (weak.lock()->calls != 1 || seen.device != &ids[0] || seen.encoder != &ids[1] ||
      seen.target != &ids[2] || seen.width != 17 || seen.height != 13) return 7;
  first.reset();
  if (!pass->expired() || other->expired() || fresh->expired() ||
      NativeSubmission::bind(std::array{pass}, metal, first) || first ||
      NativeSubmission::bind(std::array{pass}, metal, second)) return 8;
  pass.reset();
  if (!weak.expired()) return 9;
  second.reset();
  return other->expired() && fresh->expired() ? 0 : 10;
}
