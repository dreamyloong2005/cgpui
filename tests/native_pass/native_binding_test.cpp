#include "test_adapter.hpp"
#include "../../src/renderer/native_submission_internal.hpp"

#include <array>
#include <barrier>
#include <thread>

namespace {
using namespace cgpui;
using detail::NativeSubmission;
using Owner = std::shared_ptr<detail::NativeDevice>;
using native_test::backend;

NativePass::Handle make(std::shared_ptr<unsigned> counter = {}) {
  return native_test::make_pass({12,16}, counter, [](const native_test::Context& context, void* data) noexcept {
    if (data) *static_cast<unsigned*>(data) += context.width;
  }).value();
}

bool race() {
  std::array owners{Owner{}, Owner{}};
  const auto a = make(), b = make();
  const std::array jobs{std::array{a,b}, std::array{b,a}};
  std::barrier start(2);
  bool results[2]{};
  auto bind = [&](unsigned i) {
    start.arrive_and_wait();
    results[i] = NativeSubmission::bind(jobs[i], backend, owners[i]).has_value();
  };
  std::thread t(bind, 0);
  bind(1);
  t.join();
  if (results[0] == results[1]) return false;
  const auto winner = results[1] ? 1u : 0u;
  if (owners[1-winner] || !NativeSubmission::bind(jobs[1-winner], backend, owners[winner])) return false;
  owners[winner].reset();
  return a->expired() && b->expired();
}
} // namespace

int main() {
  Owner first, second;
  auto counter = std::make_shared<unsigned>();
  std::weak_ptr<unsigned> weak = counter;
  {
    const auto a = make(counter), b = make(), c = make();
    counter.reset();
    auto mismatch = NativeSubmission::bind(std::array{a}, RendererBackend::dx12, first);
    if (mismatch || mismatch.error().code != ErrorCode::unsupported_platform || first || a->expired()) return 1;
    if (!NativeSubmission::bind(std::array{a,a}, backend, first) ||
        !NativeSubmission::bind(std::array{b}, backend, second)) return 2;
    // The failed batch must not strand c on the wrong window.
    if (NativeSubmission::bind(std::array{c,b}, backend, first) ||
        !NativeSubmission::bind(std::array{b,c}, backend, second) || *weak.lock() != 0) return 3;
    NativeSubmission::record(*a, native_test::Context{.width = a->width, .height = a->height});
    if (*weak.lock() != 12) return 4;
    first.reset();
    if (!a->expired() || b->expired() || c->expired() || NativeSubmission::bind(std::array{a}, backend, first) ||
        NativeSubmission::bind(std::array{a}, backend, second) || first) return 5;
    second.reset();
    if (!b->expired() || !c->expired()) return 6;
  }
  if (!weak.expired()) return 7;
  for (int i = 0; i < 16; ++i) if (!race()) return 8;
  return 0;
}
