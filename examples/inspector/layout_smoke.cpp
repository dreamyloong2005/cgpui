#include "layout_smoke.hpp"

#include "cgpui/prelude.hpp"

#include <algorithm>
#include <cmath>
#include <cstdlib>
#include <iostream>

namespace inspector {
using namespace cgpui;
namespace {
bool same_adapter(const RendererBackendInfo& scene, const RendererBackendInfo& panel) {
  if (scene.adapter_name.empty() || scene.adapter_name != panel.adapter_name ||
      scene.vendor_id != panel.vendor_id || scene.adapter_luid != panel.adapter_luid ||
      scene.software_adapter != panel.software_adapter || !scene.fallback_reason.empty() ||
      !panel.fallback_reason.empty()) return false;
  const auto* requested = std::getenv("CGPUI_DX12_ADAPTER");
  if (!requested || !*requested) return true;
  if (scene.backend != RendererBackend::dx12) return false;
  const std::string_view adapter = requested;
  if (adapter == "warp") return scene.software_adapter;
  if (adapter == "minimum_power" || adapter == "high_performance") return !scene.software_adapter;
  return true; // Numeric adapter selection is strict in the DX12 factory.
}
} // namespace

bool LayoutSmoke::matches(Point point, Color color, std::string_view diagnosis) const {
  if (!contains(Rect{{}, frame.viewport}, point)) return false;
  const auto pixel = pixels.pixel_rgba8(static_cast<unsigned>(point.x * pixels.width / frame.viewport.width),
                                        static_cast<unsigned>(point.y * pixels.height / frame.viewport.height));
  if (!pixel || (*pixel)[3] != 255) return false;
  const auto channel_matches = [&](float linear, int channel) {
    const auto encoded = pixels.encoding == RendererFramePixelEncoding::linear ? linear :
        linear <= .0031308F ? 12.92F * linear : 1.055F * std::pow(linear, 1.F / 2.4F) - .055F;
    return std::abs((*pixel)[channel] - encoded * 255) <= 3;
  };
  if (channel_matches(color.r, 0) && channel_matches(color.g, 1) && channel_matches(color.b, 2)) return true;
  std::cerr << diagnosis << point.x << ',' << point.y << " encoding=" << int(pixels.encoding)
            << " rgb=" << int((*pixel)[0]) << ',' << int((*pixel)[1]) << ',' << int((*pixel)[2]) << '\n';
  return false;
}

bool LayoutSmoke::controls(std::size_t parent, std::size_t child, Rect pick,
                           std::string_view next, std::string_view again) const {
  const NodeHandle outer{frame.key, parent}, nested{frame.key, child};
  const auto box = devtools::fit_preview(layout::canvas, frame.viewport, pixels).outline(pick);
  if (!box || panel.selected() != outer) return false;
  const Point center{box->origin.x + box->size.width / 2, box->origin.y + box->size.height / 2};
  panel.handle_event(PointerButton{.button = MouseButton::left, .pressed = true, .position = center}, cx);
  if (panel.selected() != nested) return false;
  for (const auto expected : {next, again}) {
    if (!panel.handle_event(KeyboardKey{.key_code = 117}, cx).consumed) return false;
    PaintList list;
    panel.paint(list, cx.viewport_size);
    if (!std::ranges::any_of(list.commands(), [&](const auto& command) {
          return command.kind == PaintCommandKind::text && command.text.content.contains(expected);
        })) return false;
  }
  panel.handle_event(KeyboardKey{.key_code = 38}, cx);
  return panel.selected() == outer;
}

bool Session::verify_layout(const ViewContext& cx, std::string_view backend) {
  const auto frame = ticket.frame();
  const auto pixels = ticket.pixels();
  const auto id = ticket.id();
  const bool second = smoke_ == Smoke::second;
  if (!frame || !pixels || !pixels->valid() || ticket.status() != CaptureStatus::ready ||
      root == other || target != (second ? other : root) || id.earliest.window != target ||
      !id.request || (second && (!first_layout_request_ || id.request == first_layout_request_))) return false;
  const auto& info = frame->backend;
  const auto device = cx.renderer.backend_info();
  if (!same_adapter(info, device)) {
    std::cerr << "Inspector device mismatch backend=" << backend << " adapter=" << info.adapter_name
              << " software=" << info.software_adapter << " fallback=" << info.fallback_reason
              << " panel_adapter=" << device.adapter_name << " panel_fallback=" << device.fallback_reason << '\n';
    return false;
  }
  auto* panel = dynamic_cast<Panel*>(cx.runtime.find_view(cx.view_id));
  const auto sequence = [&] {
    const auto* record = cx.runtime.window_runtime_record(target);
    if (!record || !record->active) return -1;
    return record->last_event_dispatch ? record->last_event_dispatch->sequence : 0;
  };
  const auto before = sequence();
  if (!panel || before < 0) return false;
  const LayoutSmoke probe{*frame, *pixels, *panel, cx};
  if (!(grid_mode ? probe.grid(second) : probe.flex(second)) || sequence() != before ||
      timeline.active() || ticket.frame() != frame || observer->latest(target) != frame) return false;
  if (!second) first_layout_request_ = id.request;
  std::cout << (grid_mode ? "grid" : "flex") << " inspector target=" << target.value << " request=" << id.request
            << " frame=" << frame->key.present_sequence << (grid_mode ? " rtl=" : " reverse=") << second
            << " backend=" << backend << " adapter=" << info.adapter_name << " software=" << info.software_adapter
            << " fallback=none image=1 pixels=3 nested=ok F6=ok parent=ok forwarded=0 input=injected physical=unverified\n";
  return true;
}
} // namespace inspector
