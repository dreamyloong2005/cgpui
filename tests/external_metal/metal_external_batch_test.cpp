// SDK-independent batch acquisition, publication and completion pins.
#include "../../src/renderer/metal/metal_external_batch_internal.hpp"
#include "../../src/renderer/metal/metal_native_reuse_internal.hpp"

#include <algorithm>

namespace {
using namespace cgpui;
using namespace cgpui::detail;
using enum ExternalImageStatus;

struct Point {
  std::uint64_t reached = 0;
  unsigned polls = 0;
};

std::uint64_t read_point(void* event) noexcept {
  auto& point = *static_cast<Point*>(event);
  ++point.polls;
  return point.reached;
}

NativePass::Handle pass(const std::shared_ptr<MetalExternalImage>& source) {
  return make_metal_external_image({32,24}, source, [](const MetalImageRequest&, void* data) noexcept {
    return *static_cast<MetalExternalImage*>(data);
  }).value();
}

auto publication() {
  auto source = std::make_shared<MetalExternalImage>();
  source->status = ready;
  source->lease = std::make_shared<unsigned>(1);
  source->texture = source->lease.get();
  return source;
}

bool aliases() {
  Point point;
  auto read = publication();
  read->event = &point;
  read->value = 7;
  auto write = std::make_shared<MetalExternalImage>(*read);
  write->event = nullptr;
  write->value = 0;
  write->status = record;
  write->produce = [](void*, void*) noexcept {};
  std::array jobs{pass(read), pass(write)};
  std::shared_ptr<NativeDevice> device;
  MetalExternalBatch batch;
  if (!NativeSubmission::bind(jobs, RendererBackend::metal, device)) return false;
  for (int order = 0; order < 2; ++order) {
    const auto duplicate = batch.collect(device.get(), jobs);
    if (duplicate || duplicate.error().code != ErrorCode::invalid_argument ||
        !duplicate.error().message.contains("Duplicate") || point.polls) return false;
    device->discard();
    std::ranges::reverse(jobs);
  }
  *write = {};
  if (!batch.collect(device.get(), jobs) || !batch.poll(read_point) || point.polls != 1) return false;
  for (const auto& image : batch.imports)
    if (image && (image->texture || image->lease || image->event || image->value || image->produce)) return false;
  return batch.imports[0] && batch.imports[1] && !batch.imports[2] && !batch.imports[3];
}

bool handoff() {
  Point point;
  auto cpu = publication(), first = publication(), second = publication();
  auto signal = std::make_shared<std::atomic_bool>(false);
  cpu->completed = signal;
  first->event = second->event = &point;
  first->value = 4;
  second->value = 5;
  const std::array jobs{pass(cpu), pass(first), pass(second)};
  std::shared_ptr<NativeDevice> device;
  MetalExternalBatch batch;
  if (!NativeSubmission::bind(jobs, RendererBackend::metal, device)) return false;
  const auto poll = [&] { return batch.collect(device.get(), jobs) && batch.poll(read_point); };
  auto& slots = batch.imports;
  point.reached = 4;
  if (!poll() || slots[0]->texture || slots[1]->texture != first->texture ||
      slots[2]->texture || point.polls != 2) return false;
  point.reached = UINT64_MAX;
  if (poll()) return false;
  point.reached = 6;
  signal->store(true, std::memory_order_release);
  if (!poll() || slots[0]->texture != cpu->texture || slots[1]->texture != first->texture ||
      slots[2]->texture != second->texture) return false;

  // Drop all producer and cache ownership. Two batches sample the same
  // texture. An out-of-order completion must not free it for the other.
  struct Target { NativePass::Handle pass; MetalImport external; };
  std::vector<Target> targets{{jobs[2], slots[2]}};
  std::weak_ptr<void> lease = second->lease;
  const auto a = metal_native_pins(targets), b = metal_native_pins(targets);
  targets.clear();
  *second = {};
  device.reset();
  batch = {};
  b->fill({});
  if (lease.expired() || !jobs[2]->expired()) return false;
  a->fill({});
  return lease.expired();
}
} // namespace

int main() { return aliases() && handoff() ? 0 : 1; }
