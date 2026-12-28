#include "probe.hpp"
#include "../support/frame_wait_test_support.hpp"
#include "../support/linear_pixel_check.hpp"
#include "../../src/ui/ui_paint_internal.hpp"

#include <iostream>
#include <thread>

namespace lab::external {
namespace {
using namespace cgpui;

auto begin_probe_frame(Renderer& renderer) {
  return cgpui_test::wait_for_test_frame(renderer,
      {.message_owner = std::this_thread::get_id(), .describe_timeout = true});
}

bool compare(const RendererFramePixels& pixels, const DockScene& dock, unsigned number,
             bool visible, bool expand) {
  using Pixel = std::array<std::uint8_t, 4>;
  cgpui_test::LinearPixelCheck check{pixels, "external"};
  const unsigned scale = expand ? 2 : 1;
  const unsigned bar = unsigned(dock.tile.size.width) / 8;
  for (unsigned j = 0; j < dock.tile.size.height; ++j) {
    for (unsigned i = 0; i < dock.tile.size.width; ++i) {
      const unsigned x = unsigned(dock.tile.origin.x) + i, y = unsigned(dock.tile.origin.y) + j;
      Pixel expected{0,0,255,255};
      if (number && visible) {
        expected[0] = number & (1u << (i / bar)) ? 255 : 0;
        expected[1] = (j / scale) % 5 ? 0 : 255;
        expected[2] = (i / scale + j / scale) < (number & 15) ? 255 : 0;
      }
      if (x - unsigned(dock.overlay.origin.x) < 6 && y - unsigned(dock.overlay.origin.y) < 4)
        expected = {255,255,255,255};
      if (!check.match(x,y,expected,1)) return false;
    }
  }
  for (unsigned y = 0; y < 12; ++y)
    for (unsigned x = 0; x < 12; ++x)
      if (!check.match(unsigned(dock.marker.origin.x) + x, unsigned(dock.marker.origin.y) + y,
                       {255,0,255,255}, 1)) return false;
  std::cout << "external.reference frame=" << number << " visible=" << visible << " scale=" << scale
            << " pixels=" << check.count << " max_linear_byte_error=" << check.peak << '\n';
  return true;
}

bool paint(RenderFrame& frame, DockScene& dock, const NativePass::Handle& pass, bool visible, bool expand) {
  PaintList list;
  if (!dock.paint(list, pass, visible, expand)) return false;
  frame.clear({0,0,0,1});
  for (const auto& command : list.commands()) submit_paint_command_to_frame(frame, command, nullptr);
  return true;
}
} // namespace

bool Scenario::show(const NativePass::Handle& pass, unsigned number, bool visible, bool expand, bool capture) {
  auto frame = begin_probe_frame(renderer);
  if (!frame) {
    std::cerr << "Frame " << number << " admission: " << frame.error().message << '\n';
    return false;
  }
  if (capture) {
    if (auto result = (*frame)->request_pixel_capture(); !result) {
      std::cerr << "Frame " << number << " capture request: " << result.error().message << '\n';
      return false;
    }
  }
  if (!paint(**frame, dock, pass, visible, expand)) {
    std::cerr << "Frame " << number << " Dock layout/paint failed\n";
    return false;
  }
  auto ok = (*frame)->present();
  if (!ok) {
    std::cerr << ok.error().message << '\n';
    return false;
  }
  if (!capture) return true;
  const auto* pixels = renderer.last_frame_pixels();
  if (!pixels || !pixels->valid()) {
    std::cerr << "Frame " << number << " missing readback\n";
    return false;
  }
  return compare(*pixels, dock, number, visible, expand);
}

bool Scenario::reject(const NativePass::Handle& pass, std::string_view reason, const NativePass::Handle& extra) {
  auto* last = renderer.last_frame_pixels();
  const auto history = last ? last->rgba8 : std::vector<std::uint8_t>{};
  auto frame = begin_probe_frame(renderer);
  if (!frame) {
    std::cerr << "Reject " << reason << " admission: " << frame.error().message << '\n';
    return false;
  }
  if (!(*frame)->request_pixel_capture() || !paint(**frame, dock, pass, true, false)) return false;
  if (extra) (*frame)->draw_image({.bounds = {{8,8},{32,24}},
      .asset = {.id = {78}, .logical_size = {32,24}, .pixel_width = 32, .pixel_height = 24},
      .native_pass = extra});
  const auto result = (*frame)->present();
  const bool stale = reason == "expired" || reason == "foreign";
  if (result || result.error().code != ErrorCode::invalid_argument ||
      !result.error().message.contains(stale ? "native pass device" : "external image")) {
    std::cerr << reason << ": " << (result ? "unexpected success" : result.error().message) << '\n';
    return false;
  }
  const auto* now = renderer.last_frame_pixels();
  if (history.empty() ? now != nullptr : !now || now->rgba8 != history) return false;
  std::cout << "external.rejected reason=" << reason << '\n';
  return true;
}
} // namespace lab::external
