#include "trace.hpp"

#include <cmath>
#include <ostream>

namespace lab::static_theme {
using namespace cgpui;
namespace {

bool same_device(const RendererBackendInfo& a, const RendererBackendInfo& b) {
  return a.backend == b.backend && a.adapter_name == b.adapter_name && a.adapter_luid == b.adapter_luid &&
         a.vendor_id == b.vendor_id && a.device_generation == b.device_generation &&
         a.software_adapter == b.software_adapter && a.fallback_reason.empty() && b.fallback_reason.empty();
}

// Preserve the complete name without depending on the console code page
// or treating spaces in a device name as protocol separators.
std::string encoded_name(std::string_view name) {
  constexpr char digits[] = "0123456789abcdef";
  std::string hex;
  for (unsigned char c : name) {
    hex += digits[c >> 4];
    hex += digits[c & 15];
  }
  return hex;
}
} // namespace

Trace::Trace(RendererBackend backend, bool observed) : requested_(backend), observed_(observed) {
  rows_.reserve(total);
}

bool Trace::append(const RuntimeDiagnosticsSnapshot& state, const RendererBackendInfo& device,
                   float scale, const FrameSample* observation, bool dark,
                   std::int64_t elapsed, Allocations allocations, unsigned attempts) {
  const auto& record = state.last_render_record;
  const auto& stats = state.last_frame_statistics;
  if (!attempts || rows_.size() >= total || elapsed <= (rows_.empty() ? 0 : rows_.back().elapsed) ||
      !record || record->tree_kind != RenderTreeKind::static_element_tree || record->static_node_count != 1001 ||
      record->viewport_size.width != 400 || record->viewport_size.height != 240 ||
      !stats || !stats->renderer_frame || stats->frame_index != static_cast<int>(rows_.size()) + 1 ||
      stats->present_count != 1 || stats->solid_rect_command_count != 1001 ||
      !stats->submitted_command_count || stats->skipped_command_count) return false;
  const auto& r = *stats->renderer_frame;
  if (r.timings.saturated || r.timings.queue_submission_nanoseconds > r.timings.total_nanoseconds ||
      r.upload_bytes.saturated || r.submitted_draws.saturated || !r.submitted_draws.total_count ||
      r.dropped_resource_count || r.unsupported_primitive_count || r.missing_submission_resource_count ||
      r.dropped_draws.total_count || r.dropped_draws.saturated) return false;
  if (observed_ != bool(observation) || (observation &&
      (!observation->ui_timings || observation->statistics.frame_index != stats->frame_index ||
       observation->nodes.size() != 1001 || !same_device(observation->backend, device)))) return false;
  if (device.backend != requested_ || requested_ == RendererBackend::unknown || device.adapter_name.empty() ||
      !device.fallback_reason.empty() || !std::isfinite(scale) || scale < .1F || scale > 32) return false;
  if (rows_.empty()) {
    device_ = device;
    scale_ = scale;
  } else if (scale_ != scale || !same_device(device_, device)) return false;
  rows_.push_back({dark, elapsed, allocations, attempts, stats->submitted_command_count, r.timings.total_nanoseconds,
                   r.timings.queue_submission_nanoseconds, r.upload_bytes.total_byte_count, r.submitted_draws.total_count,
                   observation ? *observation->ui_timings : UiTimings{}});
  return true;
}

bool Trace::write(std::ostream& out, std::string_view mode) const {
  if (rows_.size() != total || (mode != "stable" && mode != "alternate")) return false;
  for (unsigned i = 0; i < total; ++i)
    if (rows_[i].dark != (mode == "alternate" && i % 2 == 1)) return false;
  const auto backend = requested_ == RendererBackend::dx12 ? "dx12" :
                       requested_ == RendererBackend::vulkan ? "vulkan" : "metal";
  out << "theme.begin mode=" << mode << " backend=" << backend << " software=" << unsigned(device_.software_adapter)
      << " vendor=" << device_.vendor_id << " luid=" << device_.adapter_luid.value_or(0)
      << " adapter=" << encoded_name(device_.adapter_name) << " width=400 height=240 scale_milli=" << std::lround(scale_ * 1000)
      << " nodes=1001 warmup=" << warmup << " frames=" << samples << " observed=" << unsigned(observed_) << '\n';
  for (unsigned i = 0; i < total; ++i) {
    const auto& r = rows_[i];
    out << "theme.frame i=" << i << " dark=" << unsigned(r.dark) << " elapsed_ns=" << r.elapsed
        << " calls=" << r.allocated.calls << " bytes=" << r.allocated.bytes << " commands=" << r.commands
        << " backend_ns=" << r.backend_ns << " submit_ns=" << r.submit_ns
        << " uploads=" << r.uploads << " draws=" << r.draws << " attempts=" << r.attempts;
    if (observed_) out << " render_ns=" << r.ui.build_ns << " layout_ns=" << r.ui.layout_ns
                       << " paint_ns=" << r.ui.paint_ns << " forward_ns=" << r.ui.submit_ns;
    out << '\n';
  }
  out << "theme.end frames=" << total << std::endl;
  return out.good();
}

} // namespace lab::static_theme
