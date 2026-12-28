#include "vulkan_damage_layers_test_support.hpp"
#include "vulkan_damage_pixel_test_support.hpp"
#include "vulkan_damage_sequence_test_support.hpp"
#include "vulkan_device_recovery_scene_test_support.hpp"

#include <cstdio>
#include <cstdlib>
#include <utility>

namespace cgpui_test {
namespace {
using namespace cgpui;
constexpr unsigned caret(unsigned i) { return 4 + i % 27; }

struct Slot {
  DamageSequence sequence;
  unsigned previous = 0;
};

struct Coverage {
  std::map<std::uint32_t, Slot> slots;
  std::vector<unsigned> completed;

  bool check(const DamagePass& pass, unsigned i, unsigned layer, bool enabled,
             const std::vector<RendererFramePixels>& reference) {
    if (pass.generation != 1 || pass.clipped == enabled) return false;
    const auto size = pass.area.extent;
    const bool partial = size.width != pass.extent.width || size.height != pass.extent.height;
    if (!enabled) return !partial;
    auto& slot = slots[pass.image];
    const auto recovered = slot.sequence.observe(caret(i), layer, partial, true);
    if (!recovered) return false;
    if (partial && !changes_inside(pass.area, reference.at(slot.previous), reference.at(i))) return false;
    if (*recovered) ++completed.at(*recovered);
    slot.previous = i;
    return true;
  }
};

struct Oracle {
  RendererBackendInfo adapter;
  std::vector<RendererFramePixels> pixels;
};

bool marker(const RendererFramePixels& pixels, const RendererDrawCounts& draws, unsigned i) {
  return draws.text_selection_count == 1 && draws.text_caret_count == 1 &&
      pixel_near(pixels, caret(i) - 1, 44, {0, 0, 255, 255}) &&
      pixel_near(pixels, caret(i), 44, {0, 255, 0, 255}) &&
      pixel_near(pixels, caret(i) + 1, 44, {0, 255, 0, 255}) &&
      pixel_near(pixels, caret(i) + 2, 44, {0, 0, 255, 255}) &&
      pixel_near(pixels, 3, 39, {0, 0, 255, 255}) && pixel_near(pixels, 60, 60, {0, 0, 0, 255});
}

int replay(Oracle& oracle, bool enabled, unsigned width, unsigned height, const DamageLayers& scene,
           const EffectHandle& effect) {
  if (_putenv_s("CGPUI_VULKAN_PARTIAL_REDRAW", enabled ? "1" : "") || !ensure_vulkan_windows_loader()) return 1;
  DamageTrace trace;
  RendererPixelTestWindow window(L"CGPUIDamageMixed", L"Vulkan mixed redraw");
  if (!trace.installed() || !window.valid()) return 2;
  auto renderer = create_vulkan_renderer({.native_surface = window.surface(),
      .framebuffer_size = window.resize_client(width, height), .scale = {1}, .transparent_background = false});
  if (!renderer || !*renderer) return 3;
  const auto info = (*renderer)->backend_info();
  if (!enabled) oracle.adapter = info;
  if (!validate_pixel_backend_info(RendererBackend::vulkan, info) || info.adapter_luid != oracle.adapter.adapter_luid ||
      info.adapter_name != oracle.adapter.adapter_name || info.vendor_id != oracle.adapter.vendor_id ||
      info.software_adapter != oracle.adapter.software_adapter ||
      (effect && (!(*renderer)->effect_support().supported || !(*renderer)->prepare_effect(effect)))) return 4;
  Coverage coverage;
  coverage.completed.resize(scene.layers.size() + 1);
  // Independent bounds for the 20x20 panels. Grow by one AA pixel and
  // ceil(3 * sigma) = 12 on every side, clamp, then sample at factor 1.
  const VkExtent2D regions[]{{39, 39}, {width == 64 ? 39u : 46u, 39}};
  const auto frames = 10 * (2 * scene.layers.size() + 1);
  bool allocated = false;
  for (unsigned i = 0; i < frames; ++i) {
    pump_messages();
    const auto layer = i / 10 % 2 ? 1 + i / 20 : 0;
    const auto blurs = layer ? scene.layers[layer - 1].backdrops : 0;
    allocated |= blurs != 0;
    trace.begin_frame();
    auto frame = begin_pixel_capture(**renderer);
    if (!frame) return 5;
    (*frame)->clear({0, 0, 0, 1});
    (*frame)->draw_text_selection({.rect = {{2, 38}, {32, 14}}, .color = {0, 0, 1, 1}});
    scene.paint(**frame, layer, i, effect);
    (*frame)->draw_text_caret({.rect = {{static_cast<float>(caret(i)), 40}, {2, 10}}, .color = {0, 1, 0, 1}});
    if (!pixel_test_ok((*frame)->present(), "mixed replay present")) return 6;
    if (blurs > std::size(regions)) return 5;
    const auto pass = trace.completed_pass(std::span(regions).first(blurs));
    auto pixels = completed_pixel_capture(**renderer);
    const auto* snapshot = (*renderer)->last_frame_diagnostic_snapshot();
    if (!pixels || !pass || !snapshot || pass->extent.width != width || pass->extent.height != height ||
        pixels->width != width || pixels->height != height || !coverage.check(*pass, i, layer, enabled, oracle.pixels) ||
        !snapshot->dropped_resources.empty() || !marker(*pixels, snapshot->submitted_draws, i) ||
        snapshot->submitted_draws.backdrop_blur_count != blurs || snapshot->backdrop_blur.blurred_backdrop_count != blurs ||
        snapshot->backdrop_blur.offscreen_pass_count != (blurs ? 4 * blurs + 1 : 0) ||
        snapshot->backdrop_blur.offscreen_targets_allocated != allocated ||
        !scene.visible(*pixels, *snapshot, layer, i) || (enabled && !recovery_same_pixels(&*pixels, oracle.pixels.at(i)))) {
      std::fprintf(stderr, "%s failed: width=%u enabled=%d step=%u pass=%d\n",
                   scene.report, width, enabled, i, int(pass.has_value()));
      return 7;
    }
    if (!enabled) oracle.pixels.push_back(std::move(*pixels));
  }
  if (!enabled) return 0;
  std::printf("%s size=%ux%u frames=%zu images=%zu", scene.report, width, height, frames, coverage.slots.size());
  bool complete = true;
  for (std::size_t i = 0; i < scene.layers.size(); ++i) {
    const auto n = coverage.completed[i + 1];
    std::printf(" %s=%u", scene.layers[i].label, n);
    complete &= n != 0;
  }
  std::printf(" adapter=%s software=%d luid=%llu\n", info.adapter_name.c_str(), info.software_adapter,
              static_cast<unsigned long long>(info.adapter_luid.value_or(0)));
  return complete ? 0 : 8;
}
} // namespace

int verify_damage_layers(const DamageLayers& scene, const EffectHandle& effect) {
  VulkanRecoveryDeadline deadline;
  if (!deadline.valid() || scene.layers.empty()) return 9;
  for (unsigned width : {64u, 96u}) {
    const auto height = width == 64 ? 64u : 80u;
    Oracle oracle;
    if (const int rc = replay(oracle, false, width, height, scene, effect)) return rc;
    if (const int rc = replay(oracle, true, width, height, scene, effect)) return 10 + rc;
  }
  return std::fflush(stdout) || std::ferror(stdout);
}
} // namespace cgpui_test
