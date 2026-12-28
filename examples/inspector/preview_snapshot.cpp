#include "preview_host.hpp"
#include "preview_controls.hpp"

#include "cgpui/prelude.hpp"

#include <charconv>
#include <cmath>

namespace inspector {
using namespace cgpui;
using std::to_string;

namespace {
std::string rect(Rect r) {
  return to_string(r.origin.x) + "," + to_string(r.origin.y) + "," +
         to_string(r.size.width) + "," + to_string(r.size.height);
}

NativeSurfaceHandle surface_of(WindowRuntime& runtime, WindowRuntimeId id) {
  const auto* record = runtime.window_runtime_record(id);
  return record && record->window ? record->window->native_surface() : NativeSurfaceHandle{};
}

std::string system_name(const NativeSurfaceHandle& surface) {
  if (const auto* s = std::get_if<Win32SurfaceHandle>(&surface); s && s->hwnd) return "win32";
  if (const auto* s = std::get_if<WaylandSurfaceHandle>(&surface); s && s->display && s->surface) return "wayland";
  if (const auto* s = std::get_if<X11SurfaceHandle>(&surface); s && s->display && s->window) return "x11";
  if (const auto* s = std::get_if<MetalSurfaceHandle>(&surface); s && s->layer) return "cocoa";
  return {};
}

std::string identity(FrameKey key) {
  return to_string(key.window.value) + "," + to_string(key.generation) + "," + to_string(key.present_sequence);
}
} // namespace

std::optional<int> progress_percent(const FrameSample& frame) {
  if (frame.statistics.present_count != 1 || !progress_controls(frame)) return {};
  const auto& bar = frame.nodes[1];
  if (bar.key != "demo/bar" || bar.parent != 0 || bar.role != AccessibilityRole::label ||
      !bar.value.ends_with('%')) return {};
  int value = 0;
  const auto* end = bar.value.data() + bar.value.size() - 1;
  const auto [next, ec] = std::from_chars(bar.value.data(), end, value);
  if (ec != std::errc{} || next != end || value < 0 || value > 100 || bar.value != to_string(value) + "%") return {};
  return value;
}

std::string progress_fields(const FrameSample& frame, int percent) {
  // No names, arbitrary values, input text, paths or raw events cross the pipe.
  const auto controls = progress_controls(frame);
  if (!controls) return {};
  auto fields = "frame=" + to_string(frame.key.present_sequence) + " revision=" + to_string(frame.resource_revision) +
                " viewport=" + to_string(frame.viewport.width) + "," + to_string(frame.viewport.height) +
                " dpi=" + to_string(frame.scale.value) + " percent=" + to_string(percent) +
                " focused=" + to_string(controls->slider && controls->slider->focused) +
                " root=0 demo/bar=" + rect(*frame.nodes[1].bounds);
  if (!controls->container) return fields + " demo/slider=" + rect(*controls->slider->bounds);
  fields += " demo/controls=" + rect(*controls->container->bounds) +
            " editing=" + to_string(controls->number && controls->number->focused);
  std::string children;
  for (std::size_t i = 3; i < frame.nodes.size(); ++i) {
    const auto& leaf = frame.nodes[i];
    if (!children.empty()) children += ",";
    children += leaf.key + (&leaf == controls->slider ? ":slider" : ":number");
    fields += " " + leaf.key + "=" + rect(*leaf.bounds);
  }
  return fields + " children=" + (children.empty() ? "-" : children);
}

std::optional<Reply> PreviewHost::windows() {
  if (!Window(runtime_, a_).active() || !Window(runtime_, b_).active()) return finish("missing");
  const auto first = sample(a_), second = sample(b_);
  if (!first || !second) return {};
  if (!restored()) return finish("schema");
  if (!progress_percent(*first) || !progress_percent(*second)) return finish("schema");
  const auto a = surface_of(runtime_, a_), b = surface_of(runtime_, b_);
  const auto system = system_name(a);
  const auto& info = first->backend;
  const auto& other = second->backend;
  if (system.empty() || system != system_name(b) || info.adapter_name.empty() ||
      info.backend == RendererBackend::unknown || info.backend != other.backend ||
      info.adapter_name != other.adapter_name || info.adapter_luid != other.adapter_luid ||
      info.vendor_id != other.vendor_id || info.software_adapter != other.software_adapter ||
      !info.fallback_reason.empty() || !other.fallback_reason.empty()) return finish("device");
  const auto ready = startup_.poll(a, b);
  if (ready == PreviewReady::Status::pending) return {};
  if (ready == PreviewReady::Status::failed) return finish("device");
  const auto backend = info.backend == RendererBackend::metal ? "metal" :
                       info.backend == RendererBackend::vulkan ? "vulkan" : "dx12";
  std::string adapter;
  constexpr auto digits = "0123456789abcdef";
  if (info.adapter_name.size() > 512) return finish("device");
  for (unsigned char c : info.adapter_name) {
    adapter += digits[c >> 4];
    adapter += digits[c & 15];
  }
  return finish("ok", "a=" + identity(first->key) + " b=" + identity(second->key) +
                (expected_seed_ ? " schema=" + to_string(expected_seed_->schema) : "") +
                " capture=" + to_string(allow_capture_) + " system=" + system + " backend=" + backend +
                " software=" + to_string(info.software_adapter) + " adapter=" + adapter);
}
} // namespace inspector
