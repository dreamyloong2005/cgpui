#include "probe.hpp"
#include "../external_image/queue_channel.hpp"

#include <iostream>

namespace lab::external::metal {
using namespace cgpui;

bool independent_queue(Probe& probe, const std::shared_ptr<Counts>& counts, NativePass::Handle& last) {
#define CHECK(...) do { if (!(__VA_ARGS__)) { std::cerr << "Queue " << __LINE__ << ": " #__VA_ARGS__ "\n"; return false; } } while (false)
  constexpr auto backend = RendererBackend::metal;
  const auto channel = std::make_shared<Channel>();
  channel->source.counts = counts;
  channel->source.publish(32, 24, 173);
  last = attach(backend, channel);
  const auto alias = attach(backend, channel);
  // No producer submission until the first pending frame has returned.
  CHECK(last && alias && probe.show(last, 0) && counts->recorded == 1);
  const auto& gate = channel->gate;
  auto pending = [&] { auto held = gate.lock(); return held && held->writer->pending(); };
  {
    const auto held = gate.lock();
    CHECK(held && held->start());
  }
  CHECK(probe.reject(last, "queue-alias", alias) && pending() && counts->polls == 3);
  CHECK(probe.show(last, 0) && pending());
  auto& renderer = probe.scene.renderer;
  const auto* pixels = renderer.last_frame_pixels();
  CHECK(pixels && pixels->valid());
  const Size resized{float(pixels->width + 16), float(pixels->height + 16)};
  CHECK(renderer.resize(resized, {1}) && pending());
  CHECK(probe.show(last, 0, true, true) && pending());
  pixels = renderer.last_frame_pixels();
  CHECK(pixels && pixels->width == resized.width && pixels->height == resized.height);
  CHECK(probe.show(last, 0) && pending());
  {
    const auto held = gate.lock();
    CHECK(held && held->open());
  }
  std::cout << "external.queue blocked_frames=3 resize=1 watchdog=0\n";
  CHECK(probe.show(last, 173, true, true) && !counts->retired);
  // Drop the publication slot on the final visible frame. The renderer
  // alone keeps the writer alive until the draw retires and the tab hides.
  channel->handoff = true;
  CHECK(probe.show(last, 173, true, false, false));
  CHECK(gate.expired() && !channel->lease.expired() && !counts->retired);
  CHECK(probe.show(last, 0, false) && counts->polls == 8);
  CHECK(drained(*counts) && channel->lease.expired() && counts->created == 1 && counts->recorded == 1);
  return true;
#undef CHECK
}

} // namespace lab::external::metal
