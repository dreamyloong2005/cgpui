#include "cgpui/renderer/external_metal.hpp"
#include "../../src/renderer/external_submission_internal.hpp"
#include "../../src/renderer/native_submission_internal.hpp"

#include <array>
#include <utility>

namespace {
using namespace cgpui;
using detail::ExternalSubmission;
using detail::NativeSubmission;
using Owner = std::shared_ptr<detail::NativeDevice>;
constexpr auto metal = RendererBackend::metal;

// Address tokens model an acquired image and a borrowed command buffer.
struct Token {
  void* recorded = nullptr;
};

struct Source {
  void* device;
  unsigned calls = 0;
  bool close = false;
  std::shared_ptr<Token> next;
  std::weak_ptr<void> seen;
};

MetalExternalImage poll(const MetalImageRequest& request, void* data) noexcept {
  auto& source = *static_cast<Source*>(data);
  ++source.calls;
  if (!request.cache || request.device != source.device || request.width != 11 || request.height != 7) return {};
  auto& slot = *request.cache;
  source.seen = slot;
  if (source.close) {
    slot.reset();
    return {.status = ExternalImageStatus::closed};
  }
  if (source.next) slot = std::move(source.next);
  if (!slot) return {};
  return {.status = ExternalImageStatus::record, .texture = slot.get(), .lease = slot,
          .produce = [](void* buffer, void* lease) noexcept { static_cast<Token*>(lease)->recorded = buffer; }};
}

NativePass::Handle make(const std::shared_ptr<Source>& source) {
  return make_metal_external_image({11,7}, source, poll).value();
}
} // namespace

int main() {
  unsigned token{}, commands{};
  auto left = std::make_shared<Source>(&token), right = std::make_shared<Source>(&token);
  const auto a = make(left), b = make(right);
  std::shared_ptr<void> injected;
  const MetalImageRequest request{&token, 11, 7, &injected};
  auto acquire = [&](const auto& pass) { return ExternalSubmission::acquire(*pass, request); };
  auto closed = [&](const auto& pass) {
    const auto image = acquire(pass);
    return image.status == ExternalImageStatus::closed && ExternalSubmission::validate(image);
  };
  auto usable = [&](const auto& pass) {
    const auto image = acquire(pass);
    return image.status == ExternalImageStatus::record && ExternalSubmission::validate(image);
  };
  Owner device, other;
  if (!closed(a) || left->calls || injected ||
      NativeSubmission::bind(std::array{a}, RendererBackend::vulkan, device) || device) return 1;
  if (!NativeSubmission::bind(std::array{a,b,a}, metal, device)) return 2;
  left->next = std::make_shared<Token>();
  right->next = std::make_shared<Token>();
  const std::weak_ptr<Token> first = left->next, second = right->next;
  if (!usable(a) || !usable(b) || injected || !left->seen.expired() || !right->seen.expired()) return 3;
  device->commit();
  device->discard();

  // Reorder the requests, stage both a replacement and an eviction, then
  // reject the frame. Neither provider can observe the other's cache slot.
  if (!NativeSubmission::bind(std::array{b,a}, metal, device)) return 4;
  left->next = std::make_shared<Token>();
  const std::weak_ptr<Token> rejected = left->next;
  right->close = true;
  if (!closed(b) || !usable(a) || rejected.expired() || first.expired() || second.expired() ||
      left->seen.lock() != first.lock() || right->seen.lock() != second.lock()) return 5;
  device->discard();
  right->close = false;
  if (!rejected.expired() || !usable(b) || right->seen.lock() != second.lock()) return 6;
  auto submitted = acquire(a);
  if (!ExternalSubmission::validate(submitted) || !submitted.produce || submitted.lease != first.lock() ||
      submitted.texture != first.lock().get() || first.lock()->recorded) return 7;
  submitted.produce(&commands, submitted.lease.get());
  if (first.lock()->recorded != &commands) return 8;
  device->commit();

  // The actual submission lease survives replacement and hide. Neither
  // eviction nor a foreign bind grants a pass a new device identity.
  left->next = std::make_shared<Token>();
  const std::weak_ptr<Token> replacement = left->next;
  right->close = true;
  if (!usable(a) || !closed(b)) return 9;
  device->commit();
  if (first.expired() || !second.expired() || replacement.expired()) return 10;
  const auto c = make(right);
  if (NativeSubmission::bind(std::array{c,a}, metal, other) || other ||
      !NativeSubmission::bind(std::array{c}, metal, other) || !usable(a) ||
      left->seen.lock() != replacement.lock()) return 11;
  device->prepare({});
  const auto calls = left->calls;
  if (!replacement.expired() || first.expired() || !closed(a) || a->expired() || left->calls != calls ||
      NativeSubmission::bind(std::array{a}, metal, other)) return 12;
  device.reset();
  if (!a->expired() || !b->expired() || c->expired() || !closed(a) || left->calls != calls || injected ||
      NativeSubmission::bind(std::array{a}, metal, device) || device || first.expired()) return 13;
  submitted = {};
  return first.expired() ? 0 : 14;
}
