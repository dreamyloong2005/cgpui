#include "pressure.hpp"
#include "queue_channel.hpp"

#include <chrono>
#include <iostream>

namespace lab::external {
namespace {
using Clock = std::chrono::steady_clock;
using namespace cgpui;

std::uint64_t elapsed(Clock::time_point from) {
  return std::chrono::duration_cast<std::chrono::nanoseconds>(Clock::now() - from).count();
}

bool frame(Scenario& scene, const NativePass::Handle& pass, unsigned number,
           unsigned index, bool capture, PressureSample& sample) {
  const bool visible = index != 3;
  const auto start = Clock::now();
  if (!scene.show(pass, index == 2 ? number : 0, visible, index == 2, capture)) return false;
  sample.ui[index] = elapsed(start);
  const auto* diagnostics = scene.renderer.last_frame_diagnostic_snapshot();
  if (!diagnostics || diagnostics->timings.saturated || !diagnostics->dropped_resources.empty() ||
      diagnostics->submitted_draws.image_count != unsigned(visible) || diagnostics->upload_bytes.image_byte_count)
    return false;
  sample.submit[index] = diagnostics->timings.queue_submission_nanoseconds;
  sample.present[index] = diagnostics->timings.presentation_nanoseconds;
  return true;
}
} // namespace

bool pressure_cycle(Scenario& scene, PressureMode mode, const std::shared_ptr<Counts>& counts,
                    unsigned number, bool capture, PressureSample& sample) {
#define CHECK(...) do { if (!(__VA_ARGS__)) { std::cerr << "Pressure " << __LINE__ << ": " #__VA_ARGS__ "\n"; return false; } } while (false)
  const auto backend = scene.renderer.backend_info().backend;
  const bool queue = mode != PressureMode::inline_record;
  const unsigned previous = counts->created.load();
  const auto start = Clock::now();
  auto channel = std::make_shared<Channel>();
  channel->fresh_dx12_queue = mode == PressureMode::queue;
  channel->source.counts = counts;
  auto pass = queue ? attach(backend, channel) : stream(backend, {channel, &channel->source});
  CHECK(pass);
  // Both paths show two pending frames, the same numbered image, then
  // the other Dock tab. The inline writer runs only on the third frame.
  if (queue) channel->source.publish(32, 24, number);
  sample.producer = elapsed(start);
  CHECK(frame(scene, pass, number, 0, capture, sample));
  if (queue) {
    const auto submit = Clock::now();
    const auto gate = channel->gate.lock();
    CHECK(gate && gate->start());
    sample.producer += elapsed(submit);
  }
  CHECK(frame(scene, pass, number, 1, capture, sample));
  CHECK(counts->created == previous + unsigned(queue) && counts->retired == previous);
  const auto ready = Clock::now();
  if (queue) {
    const auto gate = channel->gate.lock();
    CHECK(gate && gate->writer->pending() && gate->open());
    sample.blocked = true;
    channel->handoff = true;
  } else {
    channel->source.publish(32, 24, number);
  }
  sample.ready = elapsed(ready);
  CHECK(frame(scene, pass, number, 2, capture, sample));
  CHECK(channel->gate.expired() && (!queue || !channel->lease.expired()));
  CHECK(counts->created == previous + 1 && counts->recorded == previous + 1 && counts->retired == previous);
  sample.live = counts->created - counts->retired;
  CHECK(frame(scene, pass, number, 3, capture, sample));
  CHECK(channel->lease.expired() && counts->retired == previous + 1 && counts->created == previous + 1 &&
        counts->recorded == previous + 1 && counts->polls == (previous + 1) * 3 && !counts->errors);
  std::weak_ptr<const NativePass> retired = pass;
  pass.reset();
  channel.reset();
  CHECK(retired.expired());
  sample.host = elapsed(start);
  return true;
#undef CHECK
}

} // namespace lab::external
