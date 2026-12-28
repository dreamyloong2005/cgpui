#include "queue_probe.hpp"
#include "queue_channel.hpp"

#include <iostream>

namespace lab::external {
using namespace cgpui;

bool queue_cycle(Scenario& scene, Size framebuffer, bool lose_device) {
#define CHECK(...) do { if (!(__VA_ARGS__)) { std::cerr << "Queue " << __LINE__ << ": " #__VA_ARGS__ "\n"; return false; } } while (false)
  const auto backend = scene.renderer.backend_info().backend;
  const auto channel = std::make_shared<Channel>();
  channel->source.publish(32, 24, 173);
  const auto& counts = *channel->source.counts;
  const auto pass = attach(backend, channel), alias = attach(backend, channel);
  // Record into a separate command buffer, but only submit between frames.
  CHECK(pass && alias && scene.show(pass, 0));
  const auto& gate = channel->gate;
  auto pending = [&] { auto held = gate.lock(); return held && held->writer->pending(); };
  CHECK(!gate.expired() && gate.lock()->start());
  CHECK(scene.reject(pass, "queue-alias", alias) && pending());
  CHECK(scene.show(pass, 0) && pending());
#ifdef _WIN32
  if (backend == RendererBackend::vulkan) CHECK(queue_vulkan_timeout(scene, pass) && pending());
#endif
  CHECK(scene.renderer.resize(framebuffer, {1}) && pending());
  CHECK(scene.show(pass, 0, true, true) && pending());
  CHECK(scene.show(pass, 0) && pending());
  CHECK(gate.lock()->open());
  std::cout << "external.queue blocked_frames=3 resize=1 watchdog=0\n";
  CHECK(scene.show(pass, 173, true, true) && !counts.retired);
#ifdef _WIN32
  if (lose_device) {
    CHECK(queue_vulkan_loss(scene, pass) && gate.expired() && channel->lease.expired());
  } else
#endif
  {
    // Remove the cache during the last unobserved submission. Only the
    // in-flight draw may keep its writer, texture and completion point alive.
    channel->handoff = true;
    CHECK(scene.show(pass, 173, true, false, false));
    CHECK(gate.expired() && !channel->lease.expired() && !counts.retired);
    CHECK(scene.show(pass, 0, false) && channel->lease.expired());
  }
  CHECK(counts.created == 1 && counts.retired == 1 && counts.recorded == 1 && !counts.errors);
  std::cout << "external.queue created=1 retired=1 recorded=1 errors=0\n";
  return true;
#undef CHECK
}

} // namespace lab::external
