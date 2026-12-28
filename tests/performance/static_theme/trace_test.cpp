#include "trace.hpp"

#include <iostream>
#include <sstream>
#include <string>

namespace {
using namespace cgpui;
using lab::static_theme::Trace;
#define CHECK(...) do { if (!(__VA_ARGS__)) { std::cerr << __LINE__ << ": " #__VA_ARGS__ "\n"; return false; } } while (false)

bool check(bool observed) {
  RendererBackendInfo device{.backend = RendererBackend::vulkan, .adapter_name = "test", .vendor_id = 7,
                             .adapter_luid = 23, .device_generation = 1};
  Trace trace(device.backend, observed);
  RuntimeDiagnosticsSnapshot state;
  auto& tree = state.last_render_record.emplace();
  tree.tree_kind = RenderTreeKind::static_element_tree;
  tree.static_node_count = 1001;
  tree.viewport_size = {400, 240};
  auto& stats = state.last_frame_statistics.emplace();
  stats.frame_index = stats.present_count = 1;
  stats.submitted_command_count = stats.solid_rect_command_count = 1001;
  auto& backend = stats.renderer_frame.emplace();
  backend.timings.total_nanoseconds = 90;
  backend.timings.queue_submission_nanoseconds = 42;
  backend.submitted_draws.total_count = 1001;
  FrameSample sample;
  sample.statistics = stats;
  sample.backend = device;
  sample.nodes.resize(1001);
  sample.ui_timings = UiTimings{1, 2, 3, 4};
  auto* current = observed ? &sample : nullptr;
  const auto push = [&](int elapsed, float scale = 1.5F) {
    return trace.append(state, device, scale, current, !(stats.frame_index % 2), elapsed, {11, 122}, 2);
  };
  std::ostringstream output;
  CHECK(!trace.write(output, "stable") && output.str().empty());
  CHECK(!trace.append(state, device, 1.5F, current ? nullptr : &sample, false, 1, {}, 1));
  CHECK(!trace.append(state, device, 1.5F, current, false, 1, {}, 0));
  tree.tree_kind = RenderTreeKind::dynamic_element_tree;
  CHECK(!push(1));
  tree.tree_kind = RenderTreeKind::static_element_tree;
  tree.static_node_count--;
  CHECK(!push(1));
  tree.static_node_count++;
  stats.skipped_command_count++;
  CHECK(!push(1));
  stats.skipped_command_count--;
  backend.timings.saturated = true;
  CHECK(!push(1));
  backend.timings.saturated = false;
  CHECK(push(1) && !push(2));
  stats.frame_index = 2;
  if (observed) CHECK(!push(2)); // previous observation
  sample.statistics.frame_index = 2;
  CHECK(!push(1) && !push(2, 2.0F));
  device.device_generation = sample.backend.device_generation = 2;
  CHECK(!push(2));
  device.device_generation = sample.backend.device_generation = 1;
  for (unsigned i = 2; i <= Trace::total; ++i) {
    stats.frame_index = sample.statistics.frame_index = static_cast<int>(i);
    CHECK(push(static_cast<int>(i)));
  }
  CHECK(!trace.write(output, "stable") && output.str().empty());
  CHECK(trace.write(output, "alternate"));
  const auto log = output.str();
  CHECK(log.starts_with("theme.begin mode=alternate backend=vulkan software=0 vendor=7 luid=23 adapter=74657374 "));
  CHECK(log.contains(" scale_milli=1500 nodes=1001 warmup=120 frames=1200 observed="));
  CHECK(log.contains("theme.frame i=1 dark=1 elapsed_ns=2 calls=11 bytes=122 commands=1001"));
  CHECK(log.contains(" draws=1001 attempts=2"));
  CHECK(log.contains(" render_ns=1 layout_ns=2 paint_ns=3 forward_ns=4") == observed);
  CHECK(log.ends_with("theme.end frames=1321\n"));
  return true;
}
} // namespace

int main() {
  return check(false) && check(true) ? 0 : 1;
}
