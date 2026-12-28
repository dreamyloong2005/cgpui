#include "effect_target_sequence.hpp"
#include "../support/frame_wait_test_support.hpp"
#include "../support/linear_pixel_check.hpp"
#include "../support/native_probe_surface.hpp"
#include "cgpui/renderer/effect_draw.hpp"

#include <array>
#include <iostream>
#include <thread>

namespace cgpui_test {
using namespace cgpui;
namespace {
enum class Step { progress, clipped, visible };

bool rejected(const Result<void>& result, const char* stage) {
  if (!result && result.error().code == ErrorCode::unsupported_platform) return true;
  std::cerr << stage << ": " << (result ? "unexpected acceptance" : result.error().message) << '\n';
  return false;
}

bool progress(const RendererFramePixels& pixels, unsigned quarters) {
  if (!pixels.valid() || pixels.width < 8) return false;
  constexpr std::array<std::uint8_t, 4> green{0,255,0,255}, blue{0,0,255,255};
  LinearPixelCheck check{pixels, "effect.target"};
  for (unsigned i = 0; i < 4; ++i) {
    const auto x = (2 * i + 1) * pixels.width / 8;
    if (!check.match(x, pixels.height / 2, i < quarters ? green : blue, 0)) return false;
  }
  return true;
}

struct Sequence {
  Renderer& renderer;
  Size viewport;
  RendererBackendInfo device;
  RendererFramePixels previous;
  unsigned captures = 0, failures = 0;

  bool submit(Step step, const EffectHandle& program) {
    auto frame = wait_for_test_frame(renderer, {std::this_thread::get_id(), true});
    if (!frame) { std::cerr << frame.error().message << '\n'; return false; }
    if (!*frame || !(*frame)->request_pixel_capture()) return false;
    EffectDraw draw{.fallback = {.rect = {{0,0}, viewport}, .color = {1,0,1,1}}, .program = program};
    if (step == Step::clipped) draw.fallback.clip_rect = Rect{};
    // A new split on each good frame proves the readback is not stale.
    draw.params.v[0][0] = .25f * (captures + 1);
    draw.params.v[1] = {0,1,0,1};
    draw.params.v[2] = {0,0,1,1};
    (*frame)->clear({1,0,0,1});
    (*frame)->draw_effect(draw);
    const auto result = (*frame)->present();
    frame->reset();
    const auto actual = renderer.backend_info();
    if (!native_probe::same_device(device, actual) || device.device_generation != actual.device_generation)
      return false;
    const auto* pixels = renderer.last_frame_pixels();
    if (step != Step::progress) {
      if (!rejected(result, step == Step::clipped ? "clipped" : "visible")) return false;
      ++failures;
      return pixels && pixels->valid() && pixels->width == previous.width && pixels->height == previous.height &&
             pixels->encoding == previous.encoding && pixels->rgba8 == previous.rgba8;
    }
    if (!result) { std::cerr << result.error().message << '\n'; return false; }
    if (!pixels || !progress(*pixels, captures + 1)) return false;
    previous = *pixels;
    const auto* stats = renderer.last_frame_diagnostic_snapshot();
    if (!stats || stats->submitted_draws.effect_count != 1 || !stats->dropped_resources.empty()) return false;
    ++captures;
    return true;
  }
};
} // namespace

bool verify_effect_targets(Renderer& renderer, Size viewport, const EffectHandle& good, const EffectHandle& wrong) {
  Sequence sequence{renderer, viewport, renderer.backend_info(), {}};
  if (!rejected(renderer.prepare_effect(wrong), "prepare_effect")) return false;
  if (auto ok = renderer.prepare_effect(good); !ok) { std::cerr << ok.error().message << '\n'; return false; }
  for (auto step : {Step::progress, Step::clipped, Step::progress, Step::visible, Step::progress}) {
    const auto submit = [&] { return sequence.submit(step, step == Step::progress ? good : wrong); };
#if defined(__APPLE__)
    const bool ok = with_effect_frame_pool(submit);
#else
    const bool ok = submit();
#endif
    if (!ok) {
      std::cerr << "effect.target failed after captures=" << sequence.captures
                << " rejected=" << sequence.failures << '\n';
      return false;
    }
  }
  if (sequence.captures != 3 || sequence.failures != 2) return false;
  std::cout << "effect.target prepare_rejected=1 present_rejected=" << sequence.failures
            << " clipped=1 visible=1 captures=" << sequence.captures << " progress=25,50,75 pixels=ok retained=ok\n";
  return true;
}
} // namespace cgpui_test
