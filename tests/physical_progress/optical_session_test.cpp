// Synthetic renderer metadata only: no native windows, inputs or latency measurements.
#include "optical_session.hpp"

#include <limits>
#include <sstream>

namespace {
using namespace cgpui;
using optical::Session;

struct Frame {
  std::string_view system = "win32";
  RendererBackendInfo device{.backend = RendererBackend::dx12, .adapter_name = "GPU \xc2\xae",
                            .vendor_id = 7, .adapter_luid = 8, .device_generation = 1};
  Size viewport{400, 240};
  float scale = 1.5f;
  FrameStatistics stats;

  Frame() {
    stats.frame_index = 1;
    stats.present_count = stats.submitted_command_count = 1;
    stats.renderer_frame.emplace().submitted_draws.total_count = 1;
  }
  bool send(Session& session) const { return session.observe(system, device, viewport, scale, stats); }
};

bool transcript() {
  std::ostringstream out;
  Session session("A_2-x", out);
  Frame frame;
  const std::string begin = "progress-optical-v1\tbegin\tA_2-x\twin32\tdx12\t0\t1500\t1\tphysical=unverified\tGPU \xc2\xae\n";
  const std::string end = "progress-optical-v1\tend\tA_2-x\twin32\tdx12\t0\t1500\t3\tphysical=unverified\tGPU \xc2\xae\n";
  for (int i = 1; i <= 3; ++i) {
    frame.stats.frame_index = i;
    if (!frame.send(session) || out.str() != begin) return false;
  }
  return session.finish(0) && !session.finish(0) && !frame.send(session) && out.str() == begin + end;
}

bool hosts() {
  for (const auto* name : {"win32", "x11", "wayland", "cocoa"}) {
    Frame frame;
    frame.system = name;
    frame.device.backend = frame.system == "cocoa" ? RendererBackend::metal : RendererBackend::vulkan;
    frame.device.adapter_luid.reset();
    std::ostringstream out;
    Session session("clock", out);
    if (!frame.send(session) || !session.finish(0)) return false;
  }
  return true;
}

bool rejected(const auto& change, bool first = false) {
  std::ostringstream out;
  Session session("clock", out);
  Frame frame;
  if (!first) {
    if (!frame.send(session)) return false;
    ++frame.stats.frame_index;
  }
  const auto before = out.str();
  auto bad = frame;
  change(bad);
  return !bad.send(session) && !frame.send(session) && !session.finish(0) && out.str() == before;
}

bool unstable_frames() {
  return rejected([](Frame& f) { f.system = "x11"; }, true) &&
         rejected([](Frame& f) { f.device.software_adapter = true; }, true) &&
         rejected([](Frame& f) { f.device.fallback_reason = "fallback"; }, true) &&
         rejected([](Frame& f) { f.device.device_generation = 0; }, true) &&
         rejected([](Frame& f) { f.device.adapter_name = "bad\tname"; }, true) &&
         rejected([](Frame& f) { f.device.adapter_name.clear(); }, true) &&
         rejected([](Frame& f) { f.scale = std::numeric_limits<float>::quiet_NaN(); }, true) &&
         rejected([](Frame& f) { f.scale = .099f; }, true) &&
         rejected([](Frame& f) { f.scale = 32.001f; }, true) &&
         rejected([](Frame& f) { ++f.device.device_generation; }) &&
         rejected([](Frame& f) { ++f.device.vendor_id; }) &&
         rejected([](Frame& f) { f.device.adapter_luid.reset(); }) &&
         rejected([](Frame& f) { f.device.backend = RendererBackend::vulkan; }) &&
         rejected([](Frame& f) { f.device.adapter_name += '2'; }) &&
         rejected([](Frame& f) { f.scale += .0001f; }) &&
         rejected([](Frame& f) { ++f.viewport.width; }) &&
         rejected([](Frame& f) { --f.viewport.height; }) &&
         rejected([](Frame& f) { ++f.stats.frame_index; }) &&
         rejected([](Frame& f) { f.stats.present_count = 0; }) &&
         rejected([](Frame& f) { f.stats.skipped_command_count = 1; }) &&
         rejected([](Frame& f) { f.stats.renderer_frame.reset(); }) &&
         rejected([](Frame& f) { f.stats.renderer_frame->dropped_resource_count = 1; });
}

bool incomplete() {
  std::ostringstream out;
  Session empty("a", out), invalid("a!b", out), failed("b", out), missing("c", out);
  Frame frame;
  if (empty.finish(0) || frame.send(invalid) ||
      missing.observe("win32", frame.device, frame.viewport, frame.scale, std::nullopt) ||
      missing.finish(0) || !out.str().empty() || !frame.send(failed)) return false;
  const auto before = out.str();
  if (failed.finish(1) || failed.finish(0) || out.str() != before) return false;
  Session broken("clock", out);
  out.setstate(std::ios::badbit);
  return !frame.send(broken) && !broken.finish(0);
}
} // namespace

int main() {
  if (optical::valid_clock_id("") || optical::valid_clock_id("a b") || optical::valid_clock_id("a\n") ||
      optical::valid_clock_id(std::string(65, 'a')) || !optical::valid_clock_id(std::string(64, 'A'))) return 1;
  return transcript() && hosts() && unstable_frames() && incomplete() ? 0 : 2;
}
