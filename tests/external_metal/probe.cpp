#include "probe.hpp"
#include "../support/frame_pool.hpp"

#include <chrono>
#include <thread>
#include <tuple>

namespace lab::external::metal {
using namespace cgpui;

bool Probe::show(const NativePass::Handle& pass, unsigned number, bool visible, bool expand, bool capture) {
  if (!cgpui_test::with_frame_pool([&] { return scene.show(pass, number, visible, expand, capture); }))
    return false;
  const auto* stats = scene.renderer.last_frame_diagnostic_snapshot();
  const auto pending = visible && !number ? 1u : 0u;
  return !pass->expired() && stats && stats->dropped_resources.empty() &&
         stats->planned_draws.image_count == (visible ? 1u : 0u) &&
         stats->planned_draws.image_count == stats->submitted_draws.image_count + pending &&
         stats->work.pending_draw_count == pending && !stats->work.unexpected_draw_count;
}

bool Probe::reject(const NativePass::Handle& pass, std::string_view reason, const NativePass::Handle& extra) {
  // The shared rejection checks the captured bytes; the Metal diagnostics
  // must also stay on the last successful frame (or absent before it).
  const auto snapshot = [&] {
    const auto* stats = scene.renderer.last_frame_diagnostic_snapshot();
    return std::tuple{stats != nullptr, stats ? stats->work.planned_work : RendererFrameWork{},
        stats ? stats->work.submitted_work : RendererFrameWork{}, stats ? stats->timings.total_nanoseconds : 0,
        stats ? stats->planned_draws.image_count : 0, stats ? stats->submitted_draws.image_count : 0,
        !stats || stats->dropped_resources.empty()};
  };
  const auto previous = snapshot();
  return cgpui_test::with_frame_pool([&] { return scene.reject(pass, reason, extra); }) &&
         previous == snapshot();
}

bool drained(const Counts& counts) {
  using namespace std::chrono_literals;
  const auto deadline = std::chrono::steady_clock::now() + 2s;
  while (counts.retired < counts.created && std::chrono::steady_clock::now() < deadline)
    std::this_thread::sleep_for(2ms);
  return counts.retired == counts.created && !counts.errors;
}

} // namespace lab::external::metal
