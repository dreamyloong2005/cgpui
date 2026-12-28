#include "trace.hpp"
#include "cgpui/ui/runtime_context.hpp"

#include <cmath>
#include <fstream>
#include <iostream>

namespace svg_windows {
using namespace cgpui;

bool Trace::observe(const ViewContext& cx, bool alternate, bool first, std::uint64_t paint_ns) {
  const auto elapsed = std::chrono::duration_cast<std::chrono::nanoseconds>(Clock::now() - start);
  const auto info = cx.renderer.backend_info();
  if (rows.empty()) {
    device = info;
    scale = cx.scale.value;
  }
  if (info.backend != requested || !info.fallback_reason.empty() || info.adapter_name.empty() ||
      info.adapter_name != device.adapter_name || info.adapter_luid != device.adapter_luid ||
      info.vendor_id != device.vendor_id || info.device_generation != device.device_generation ||
      info.software_adapter != device.software_adapter || cx.scale.value != scale || scale <= 0 ||
      cx.viewport_size.width != 400 || cx.viewport_size.height != 240) return false;

  const auto stats = cx.diagnostics_snapshot().last_frame_statistics;
  if (!stats || !stats->renderer_frame || stats->frame_index != static_cast<int>(rows.size()) + 1 ||
      stats->present_count != 1 || stats->image_command_count != 1 || stats->skipped_command_count)
    return false;
  const auto& r = *stats->renderer_frame;
  if (r.timings.saturated || r.submitted_draws.saturated || r.upload_bytes.saturated ||
      r.submitted_draws.image_count != 1 || r.dropped_resource_count || r.unsupported_primitive_count ||
      r.missing_submission_resource_count || r.dropped_draws.total_count) return false;
  const auto bytes = r.upload_bytes.image_byte_count;
  if (first != (bytes != 0) || (first && bytes < 96 * 64 * 4) || r.upload_bytes.total_byte_count != bytes) {
    std::cerr << "Unexpected upload " << bytes << " total=" << r.upload_bytes.total_byte_count << '\n';
    return false;
  }
  rows.push_back({elapsed.count(), r.timings.total_nanoseconds, paint_ns, r.timings.queue_submission_nanoseconds,
                  bytes, alternate});
  return true;
}

bool Trace::save(const CaptureTicket& ticket, unsigned index) const {
  const auto pixels = ticket.pixels();
  const auto frame = ticket.frame();
  if (!pixels || !pixels->valid() || !frame || frame->backend.backend != requested ||
      frame->statistics.frame_index != static_cast<int>(rows.size()) ||
      pixels->width != std::lround(400 * scale) || pixels->height != std::lround(240 * scale)) return false;
  const auto filename = output / (std::to_string(index) + ".rgba");
  std::ofstream stream(filename, std::ios::binary | std::ios::noreplace);
  stream.write(reinterpret_cast<const char*>(pixels->rgba8.data()),
               static_cast<std::streamsize>(pixels->rgba8.size()));
  stream.close();
  return stream.good();
}

void Trace::print(bool vector) const {
  std::cout << "svg-window-v1 " << (vector ? "svg" : "bitmap") << ' ' << backend << ' '
            << device.software_adapter << ' ' << device.vendor_id << ' ' << device.adapter_luid.value_or(0)
            << " 400 240 " << scale << '\t' << device.adapter_name << '\n';
  for (const auto& row : rows)
    std::cout << row.elapsed << ' ' << row.frame << ' ' << row.paint
              << ' ' << row.submit << ' ' << row.uploaded << ' ' << row.alternate << '\n';
}
} // namespace svg_windows
