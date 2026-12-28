#include "cgpui/renderer/native_metal.hpp"
#include "../../src/renderer/metal/metal_native_reuse_internal.hpp"
#include "../../src/renderer/metal/metal_pass_plan_internal.hpp"

namespace {
using namespace cgpui;

unsigned calls = 0;
NativePass::Handle make(unsigned extent = 32) {
  return make_metal_native_pass({extent,extent}, {}, [](const MetalNativeContext&, void*) noexcept {
    ++calls;
  }).value();
}

struct Target {
  NativePass::Handle pass;
  unsigned output = 0;
  std::optional<MetalExternalImage> external;
};

bool budgets() {
  detail::MetalPassPlan plan;
  for (int i = 0; i < 4; ++i) {
    auto pass = make();
    if (!plan.add(pass) || !plan.add(pass)) return false;
  }
  if (plan.native.count != 4 || plan.native.pixels != 4096 || plan.meshes.count || plan.filters.count ||
      plan.computes.count || plan.inputs) return false;
  const auto fifth = plan.add(make());
  if (fifth || fifth.error().code != ErrorCode::invalid_argument || plan.native.count != 4) return false;
  detail::MetalPassPlan full;
  const auto large = make(2048);
  if (!full.add(large) || !full.add(large) || full.native.pixels != detail::max_native_pixels) return false;
  const auto extra = full.add(make(1));
  return !extra && extra.error().message.contains("budget") && full.native.count == 1 && !calls;
}

bool owned_requests() {
  detail::MetalPassPlan plan;
  const auto pass = make();
  const NativePass::Handle borrowed{NativePass::Handle{}, pass.get()};
  const auto bad = plan.add(borrowed);
  if (bad || bad.error().code != ErrorCode::invalid_argument || plan.native.count || plan.native.pixels)
    return false;
  // A duplicate address cannot turn a borrowed handle into a valid request.
  return !plan.add(NativePass::Handle{}) && plan.add(pass) && !plan.add(borrowed) &&
         plan.native.count == 1 && plan.native.pixels == 1024;
}

bool in_flight() {
  // Two commands using one allocation can finish after it has been recycled.
  // Dropping the newer completion must not release the older payload.
  std::vector<Target> committed{{make(), 77}}, next;
  const std::weak_ptr<const NativePass> old = committed[0].pass;
  const auto first = detail::metal_native_pins(committed);
  const auto second = detail::metal_native_pins(committed);
  detail::metal_assign_native_targets(committed, std::array{make()}, next);
  if (old.expired() || next[0].output != 77 || next[0].pass == old.lock()) return false;
  const std::weak_ptr<const NativePass> replacement = next[0].pass;
  const auto third = detail::metal_native_pins(next);
  next.clear();
  second->fill({});
  if (old.expired() || replacement.expired()) return false;
  first->fill({});
  if (!old.expired() || replacement.expired()) return false;
  third->fill({});
  return replacement.expired() && !calls;
}
} // namespace

int main() { return budgets() && owned_requests() && in_flight() ? 0 : 1; }
