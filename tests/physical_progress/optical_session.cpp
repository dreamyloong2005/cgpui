#include "optical_session.hpp"
#include "../support/native_probe_surface.hpp"

#include <algorithm>
#include <cmath>
#include <ostream>

namespace optical {
using namespace cgpui;
namespace {

bool supported(std::string_view system, RendererBackend backend) {
  if (backend == RendererBackend::dx12) return system == "win32";
  if (backend == RendererBackend::metal) return system == "cocoa";
  return backend == RendererBackend::vulkan && (system == "win32" || system == "x11" || system == "wayland");
}

bool hardware(std::string_view system, const RendererBackendInfo& device) {
  const auto& name = device.adapter_name;
  return supported(system, device.backend) && !device.software_adapter && device.fallback_reason.empty() &&
         device.device_generation && !name.empty() && name.front() != ' ' && name.back() != ' ' &&
         std::ranges::none_of(name, [](unsigned char c) { return c < 0x20 || c == 0x7f; });
}

bool presented(const FrameStatistics& stats, int previous) {
  if (stats.frame_index <= 0 || stats.frame_index - 1 != previous || stats.present_count != 1 ||
      !stats.submitted_command_count || stats.skipped_command_count || !stats.renderer_frame) return false;
  const auto& r = *stats.renderer_frame;
  return r.submitted_draws.total_count && !r.submitted_draws.saturated && !r.dropped_draws.total_count &&
         !r.dropped_draws.saturated && !r.dropped_resource_count && !r.unsupported_primitive_count &&
         !r.missing_submission_resource_count;
}
} // namespace

bool valid_clock_id(std::string_view id) {
  return !id.empty() && id.size() <= 64 && std::ranges::all_of(id, [](char c) {
    return (c >= 'A' && c <= 'Z') || (c >= 'a' && c <= 'z') || (c >= '0' && c <= '9') || c == '_' || c == '-';
  });
}

Session::Session(std::string_view id, std::ostream& out) : clock_id_(id), out_(out), active_(valid_clock_id(id)) {}

bool Session::observe(std::string_view system, const RendererBackendInfo& device,
                      Size viewport, float scale, const std::optional<FrameStatistics>& stats) {
  if (!active_) return false;
  // Latch any failure, including a write error or a later frame before shutdown.
  active_ = false;
  if (!stats || !presented(*stats, frames_) || !hardware(system, device)) return false;
  if (!frames_) {
    if (!std::isfinite(scale) || scale < .1f || scale > 32 || !std::isfinite(viewport.width) ||
        !std::isfinite(viewport.height) || viewport.width < 220 || viewport.height < 180) return false;
    system_ = system;
    device_ = device;
    viewport_ = viewport;
    scale_ = scale;
  } else if (system != system_ || !native_probe::same_device(device_, device) ||
             device.device_generation != device_.device_generation || device.selection != device_.selection ||
             viewport.width != viewport_.width || viewport.height != viewport_.height || scale != scale_) {
    return false;
  }
  frames_ = stats->frame_index;
  active_ = frames_ != 1 || write("begin");
  return active_;
}

bool Session::finish(int run_status) {
  if (!active_) return false;
  active_ = false;
  return !run_status && frames_ > 0 && write("end");
}

bool Session::write(std::string_view phase) const {
  out_ << "progress-optical-v1\t" << phase << '\t' << clock_id_ << '\t' << system_ << '\t'
       << native_probe::backend_name(device_.backend) << "\t0\t" << std::lround(scale_ * 1000)
       << '\t' << frames_ << "\tphysical=unverified\t" << device_.adapter_name << std::endl;
  return out_.good();
}

} // namespace optical
