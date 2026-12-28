#include "probe.hpp"

#include <iostream>
#include <thread>

namespace lab::external {
namespace {
using namespace cgpui;
#define CHECK(...) do { if (!(__VA_ARGS__)) { std::cerr << __LINE__ << ": " #__VA_ARGS__ "\n"; return false; } } while (false)

bool rejected_first_batch(Scenario& scene, RendererBackend backend) {
  auto first = std::make_shared<Source>(), bad = std::make_shared<Source>();
  first->save_next = bad->save_next = true;
  first->publish(32, 24, 11);
  bad->publish(32, 24, 12, Fault::format);
  const auto a = stream(backend, first), b = stream(backend, bad);
  CHECK(a && b && scene.reject(a, "cold-cache", b));
  // No earlier successful frame, no replacement draw or renderer shutdown
  // to flush the cache. Neither unsubmitted publication can survive.
  for (const auto& provider : {first, bad}) {
    const auto& counts = *provider->counts;
    CHECK(provider->saved.expired() && counts.created == 1 && counts.retired == 1 &&
          !counts.recorded && !counts.errors);
  }
  return true;
}

bool publications(Scenario& scene, Renderer& other, const std::shared_ptr<Source>& source,
                  const NativePass::Handle& pass) {
  const auto backend = scene.renderer.backend_info().backend;
  auto& counts = *source->counts;
  CHECK(scene.show(pass, 0) && !counts.created && counts.polls == 1);
  source->save_next = true;
  source->publish(32, 24, 37);
  CHECK(scene.show(pass, 37) && counts.created == 1 && counts.recorded == 1 && !counts.retired);
  CHECK(source->completion && !source->completion->load() && !source->saved.expired());
  Scenario second{other};
  CHECK(second.reject(pass, "foreign") && counts.polls == 2);
  source->reuse = true;
  if (backend == RendererBackend::vulkan) {
    // Different VkDevice, same physical adapter. Reject before view creation.
    CHECK(second.reject(stream(backend, source), "device"));
  }
  auto duplicate = stream(backend, source);
  CHECK(duplicate && scene.reject(pass, "alias", duplicate));
  // GPU completion is known from the successful readback, but the producer
  // deliberately withholds its publication for three full UI frames.
  for (int i = 0; i < 3; ++i) CHECK(scene.show(pass, 0));
  CHECK(counts.created == 1 && counts.recorded == 1 && !counts.retired);
  std::thread publish([signal = source->completion] { signal->store(true, std::memory_order_release); });
  publish.join();
  CHECK(scene.show(pass, 37, true, true));
  // No simultaneous alias: hand the completed, immutable image to a new
  // pass on the next frame, retaining its lease just across the hand-off.
  {
    const auto held = source->saved.lock();
    CHECK(held && scene.show(duplicate, 37));
  }
  CHECK(counts.created == 1 && counts.recorded == 1 && !counts.retired);
  std::cout << "external.signal delayed=3 imports=1 uploads=1\n";
  const auto polls = counts.polls.load();
  CHECK(scene.show(pass, 0, false, true));
  CHECK(counts.polls == polls && counts.retired == 1 && source->saved.expired() && !pass->expired());
  source->reuse = false;
  source->publish(32, 24, 58);
  CHECK(scene.show(pass, 58) && counts.recorded == 2);
  return true;
}

bool invalid(Scenario& scene, Source& source, const NativePass::Handle& pass) {
  auto& counts = *source.counts;
  auto attempt = [&](Fault fault, const char* name) {
    const auto before = counts.created.load();
    source.publish(32, 24, 60, fault);
    return scene.reject(pass, name) && counts.created == before + 1 &&
           counts.recorded == 2 && counts.retired >= before - 1 && !counts.errors;
  };
  CHECK(attempt(Fault::size, "extent") && attempt(Fault::format, "format"));
  CHECK(attempt(Fault::sync, "sync") && attempt(Fault::lease, "lease"));
  source.hide();
  CHECK(scene.show(pass, 0) && counts.retired == counts.created);
  return true;
}
} // namespace

bool exercise(Scenario& scene, Renderer& other, const std::shared_ptr<Counts>& counts) {
  const auto backend = scene.renderer.backend_info().backend;
  CHECK(rejected_first_batch(scene, backend));
  auto source = std::make_shared<Source>();
  source->counts = counts;
  const auto pass = stream(backend, source);
  CHECK(pass && publications(scene, other, source, pass));
  CHECK(invalid(scene, *source, pass));
  auto wide = stream(backend, source, 48);
  source->publish(48, 24, 66);
  CHECK(wide && scene.show(wide, 66, true, true));
  CHECK(counts->created == 7 && counts->recorded == 3 && counts->retired == 6);
  // Keep only the latest source packet. Neither it nor the application
  // owns the submitted texture; one GPU lease must outlive the frame.
  for (unsigned i = 1; i <= 12; ++i) {
    source->publish(48, 24, 66 + i);
    CHECK(scene.show(wide, 66 + i, true, true, false));
    CHECK(counts->recorded == 3 + i && counts->created == 7 + i && counts->retired == 6 + i);
  }
  std::cout << "external.uncaptured frames=12 live=1\n";
  source->publish(48, 24, 90);
  CHECK(scene.show(wide, 90));
  source->close();
  CHECK(scene.show(wide, 0) && counts->created == counts->retired);

  auto exiting = std::make_shared<Source>();
  exiting->counts = counts;
  exiting->save_next = true;
  exiting->publish(32, 24, 127);
  auto last = stream(backend, exiting);
  CHECK(last && scene.show(last, 127, true, false, false));
  const auto weak = exiting->saved;
  exiting.reset();
  CHECK(!weak.expired() && counts->created == counts->retired + 1);
  CHECK(scene.show(last, 0) && weak.expired() && counts->created == counts->retired);
  std::cout << "external.exit live=0\n";
  // Leave one unobserved submission for the renderer destructor to drain.
  auto tail = std::make_shared<Source>();
  tail->counts = counts;
  tail->publish(32, 24, 155);
  CHECK(scene.show(stream(backend, tail), 155, true, false, false));
  return !counts->errors && counts->recorded == 18 && counts->created == 22 && counts->retired == 21;
}
} // namespace lab::external
