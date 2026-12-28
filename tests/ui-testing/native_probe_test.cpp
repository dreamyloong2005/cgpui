#include "../support/native_probe_frames.hpp"
#include "../support/native_probe_surface.hpp"

namespace {
using native_probe::Frames;
using native_probe::Result;

bool reentrant_frames(Result verdict) {
  Frames frames;
  int callbacks = 0;
  auto unexpected = [&] { ++callbacks; return Result::passed; };
  // A child frame arrives during dispatch, before the new ticket is assigned.
  bool child_ready = false;
  if (frames.finished_now([&] {
        child_ready = true;
        if (frames.finished_now(unexpected)) return Result::failed;
        return Result::pending;
      }) || !child_ready || callbacks || frames.passed()) return false;
  if (!frames.finished_now([&] { return verdict; })) return false;
  // The event loop may deliver an extra frame after quit().
  return !frames.finished_now(unexpected) && !callbacks && frames.passed() == (verdict == Result::passed);
}

bool surfaces() {
  using native_probe::system_of;
  int token = 0;
  return system_of(cgpui::Win32SurfaceHandle{}).empty() &&
         system_of(cgpui::X11SurfaceHandle{&token, 0}).empty() &&
         system_of(cgpui::WaylandSurfaceHandle{nullptr, &token}).empty() &&
         system_of(cgpui::MetalSurfaceHandle{}).empty() &&
         system_of(cgpui::Win32SurfaceHandle{.hwnd = &token}) == "win32" &&
         system_of(cgpui::X11SurfaceHandle{&token, 1}) == "x11" &&
         system_of(cgpui::WaylandSurfaceHandle{&token, &token}) == "wayland" &&
         system_of(cgpui::MetalSurfaceHandle{&token}) == "cocoa";
}
} // namespace

int main() {
  if (!reentrant_frames(Result::failed) || !reentrant_frames(Result::passed)) return 1;
  if (!surfaces()) return 2;
  using native_probe::same_device;
  cgpui::RendererBackendInfo a{.backend = cgpui::RendererBackend::vulkan, .adapter_name = "GPU"};
  auto b = a;
  if (!same_device(a, b) || same_device({}, {})) return 3;
  b.software_adapter = true;
  if (same_device(a, b)) return 4;
  b = a;
  b.adapter_luid = 1;
  if (same_device(a, b)) return 5;
  b = a;
  b.fallback_reason = "unavailable";
  if (same_device(a, b) || same_device(b, a)) return 6;
  b = a;
  b.backend = cgpui::RendererBackend::dx12;
  if (same_device(a, b)) return 7;
  return 0;
}
