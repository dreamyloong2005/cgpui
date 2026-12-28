#include "queue_writer.hpp"
#include "queue_probe.hpp"

#ifdef _WIN32
#include "../renderer-dx12/dx12_recovery_test_support.hpp"
#include "../renderer-dx12/dx12_diagnostics_support.hpp"
#include "../support/frame_wait_test_support.hpp"
#include "../support/native_probe_surface.hpp"
#include "cgpui/renderer/dx12_producer.hpp"

#include <iostream>
#include <thread>

namespace lab::external {
namespace {
using namespace cgpui;
using namespace cgpui_test;

struct Publication {
  Source source;
  RendererBackendInfo before;
  std::weak_ptr<Writer> writer;
  bool remove = false, sentinel = false;
};

Dx12ExternalImage poll(const Dx12ImageRequest& request, void* payload) noexcept {
  auto& state = *static_cast<Publication*>(payload);
  ++state.source.counts->polls;
  try {
    if (!*request.cache) {
      // The previous generation's marker must be absent, even when the
      // driver happens to recycle the same address.
      constexpr GUID key{0x9193b17d,0xf23c,0x4a8b,{0xbd,0xcb,0x24,0x53,0xb7,0xf5,0xb1,0xdb}};
      auto* producer = dx12_producer_queue(request);
      unsigned previous = 0;
      UINT size = sizeof(previous);
      if (!producer || producer->GetPrivateData(key, &size, &previous) != DXGI_ERROR_NOT_FOUND ||
          FAILED(producer->SetPrivateData(key, sizeof(previous), &previous))) return {};
      Dx12ExternalImage image;
      auto writer = queue_dx12(request, state.source, image);
      if (!writer) return {};
      state.writer = writer;
      *request.cache = std::make_shared<Dx12ExternalImage>(image);
      return image;
    }
    auto image = *std::static_pointer_cast<Dx12ExternalImage>(*request.cache);
    // The test removes the real device AFTER present admission, before
    // the renderer polls the same fence. Never retain the device here.
    if (state.remove && dx12_remove_native_device(state.before))
      state.sentinel = image.fence && image.fence->GetCompletedValue() == UINT64_MAX;
    return image;
  } catch (...) {
    ++state.source.counts->errors;
    return {};
  }
}

NativePass::Handle publish(Scenario& scene, const std::shared_ptr<Publication>& state, unsigned number) {
  state->source.publish(32, 24, number);
  auto pass = make_dx12_external_image({32, 24}, state, poll).value_or(nullptr);
  if (!pass || !scene.show(pass, 0)) return {};
  // Here the gate is opened before submitting. The other queue case
  // covers a pending submission; no producer work may straddle removal.
  auto writer = state->writer.lock();
  if (!writer || !writer->unblock() || !writer->submit() || !writer->finish()) return {};
  writer.reset();
  if (!scene.show(pass, number) || state->writer.expired()) return {};
  return pass;
}
} // namespace

bool queue_dx12_recovery(cgpui::Renderer& renderer) {
  using namespace cgpui;
  using namespace cgpui_test;
  Dx12RecoveryDeadline deadline;
  auto state = std::make_shared<Publication>();
  state->before = renderer.backend_info();
  const auto& before = state->before;
  if (!deadline.done || before.backend != RendererBackend::dx12 || before.software_adapter ||
      !before.adapter_luid || !before.fallback_reason.empty()) return false;
  Scenario scene{renderer};
  auto& counts = *state->source.counts;
  const auto pass = publish(scene, state, 73);
  if (!pass || !renderer.last_frame_diagnostic_snapshot() || counts.polls != 2 ||
      counts.created != 1 || counts.recorded != 1 || counts.retired) return false;
  const auto history = *renderer.last_frame_diagnostic_snapshot();
  auto frame = wait_for_test_frame(renderer, {std::this_thread::get_id()});
  if (!frame || !(*frame)->request_pixel_capture()) return false;
  (*frame)->clear({0, 0, 0, 1});
  (*frame)->draw_image({.bounds = {{8, 8}, {32, 24}},
      .asset = {.id = {77}, .logical_size = {32, 24}, .pixel_width = 32, .pixel_height = 24},
      .native_pass = pass});
  state->remove = true;
  const auto result = (*frame)->present();
  state->remove = false;
  if (!state->sentinel || result || result.error().code != ErrorCode::frame_retry_required) {
    std::cerr << "DX12 external fence removal: sentinel=" << state->sentinel << " "
              << (result ? "unexpected success" : result.error().message) << '\n';
    return false;
  }
  frame->reset();
  const auto after = renderer.backend_info();
  if (!native_probe::same_device(before, after) || after.device_generation != before.device_generation + 1 ||
      !pass->expired() || !state->writer.expired() || counts.retired != 1 || renderer.last_frame_pixels() ||
      !diagnostic_same(renderer.last_frame_diagnostic_snapshot(), history) ||
      !scene.reject(pass, "expired") || counts.polls != 3) return false;
  const auto fresh = publish(scene, state, 95);
  if (!fresh || !scene.show(fresh, 0, false) || !state->writer.expired() || fresh->expired() ||
      counts.polls != 5 || counts.created != 2 || counts.recorded != 2 || counts.retired != 2 || counts.errors ||
      renderer.backend_info().device_generation != after.device_generation ||
      !dx12_recovered_native_device_clean(after)) return false;
  std::cout << "external.queue.dx12.recovery generation=" << before.device_generation << "->"
            << after.device_generation << " sentinel=1 expired=1 retired=2\n";
  return true;
}

} // namespace lab::external
#endif
