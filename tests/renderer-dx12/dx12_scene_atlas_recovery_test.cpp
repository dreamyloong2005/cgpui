#include "dx12_command_reuse_supplement_test_support.hpp"
#include "../../src/renderer/dx12/dx12_glyph_native_internal.hpp"
#include "../../src/renderer/dx12/dx12_image_resolve_internal.hpp"
#include "../../src/renderer/dx12/dx12_scene_internal.hpp"

using namespace cgpui;
using namespace cgpui_test;

namespace {
using Pass = ScenePass::Handle;

struct DenySubmission final : Dx12GlyphCommandApi {
  unsigned closes = 0;
  HRESULT native_close = E_UNEXPECTED;
  HRESULT reset_allocator(ID3D12CommandAllocator& allocator) noexcept override {
    return dx12_native_glyph_command_api().reset_allocator(allocator);
  }
  HRESULT reset_list(ID3D12GraphicsCommandList& list, ID3D12CommandAllocator& allocator,
                     ID3D12PipelineState* pipeline) noexcept override {
    return dx12_native_glyph_command_api().reset_list(list, allocator, pipeline);
  }
  HRESULT close(ID3D12GraphicsCommandList& list) noexcept override {
    ++closes;
    // Leave the real list closed and legal to Reset, but never execute this recording.
    native_close = dx12_native_glyph_command_api().close(list);
    return FAILED(native_close) ? native_close : E_ACCESSDENIED;
  }
};

Pass triangle(unsigned channel) {
  std::vector<std::uint8_t> texel{0, 0, 0, 255};
  texel[channel] = 255;
  const auto texture = SceneTexture::create(1, 1, std::move(texel));
  if (!texture) return {};
  const auto vertex = [](float x, float y) {
    return SceneVertex{{x, y, .5f}, {0, 0, 1}, {1, 1, 1}, {.5f, .5f}, 1};
  };
  return ScenePass::create({vertex(-1, -1), vertex(1, -1), vertex(0, 1)}, {0, 1, 2},
      {1, 0, 0, 0, 0, 1, 0, 0, 0, 0, 1, 0, 0, 0, 0, 1}, {0, 0, 0, 1}, {*texture}).value_or(nullptr);
}

// Exercise the backend below Dx12Frame::present: a failed public Present on
// a live device is terminal. Never retry that frame or clear state.failed.
Result<void> submit(Dx12State& state, const Pass& left, const Pass& right) {
  std::array<Dx12DrawCommand, 2> draws{};
  for (std::size_t i = 0; i < draws.size(); ++i) {
    auto resolved = dx12_resolve_image_draw(state, Dx12PendingImageDraw{ImageDraw{
        .bounds = {{i ? 32.f : 0.f, 0}, {32, 32}},
        .asset = {.id = {770}, .logical_size = {32, 32}, .pixel_width = 32, .pixel_height = 32},
        .sampling = ImageSamplingMode::nearest, .scene = i ? right : left}});
    if (!resolved) return std::unexpected(resolved.error());
    auto* draw = std::get_if<Dx12TexturedDraw>(&*resolved);
    if (!draw) return std::unexpected(dx12_error(E_UNEXPECTED, "missing scene"));
    draws[i] = {std::move(*draw), RendererPrimitiveKind::image, i};
  }
  return dx12_submit_frame(state, {0, 0, 0, 1}, draws, true, draws.size());
}

ID3D12Resource* atlas(Dx12State& state, const Pass& pass, bool published) {
  if (!state.texture_renderer->scenes) return nullptr;
  for (const auto& slot : state.texture_renderer->scenes->atlases)
    if (slot.source.lock() == pass->atlas && slot.published == published &&
        (published ? slot.uploaded_by.expired() : slot.uploaded_by.lock() == pass))
      return slot.resource.Get();
  return nullptr;
}

bool centers(const Dx12State& state, unsigned left, unsigned right) {
  const auto match = [&](unsigned x, unsigned channel) {
    const auto pixel = state.pixels->pixel_rgba8(x, 16);
    return pixel && (*pixel)[3] == 255 && (*pixel)[channel] >= 200 &&
           !(*pixel)[(channel + 1) % 3] && !(*pixel)[(channel + 2) % 3];
  };
  return state.pixels && state.pixels->valid() && match(16, left) && match(48, right);
}
} // namespace

int main() {
  Dx12RecoveryDeadline deadline;
  Dx12Window window;
  DenySubmission deny;
  std::atomic_bool released = false;
  auto state = srv_native_state(&window);
  const auto red = triangle(0), green = triangle(1), blue = triangle(2);
  if (!deadline.done || !state || !red || !green || !blue) return dx12_fail(1, "atlas recovery fixture");
  state->command_observation = std::make_unique<Dx12CommandObservation>(2048);
  if (!submit(*state, green, red) || !centers(*state, 1, 0) || !state->diagnostics ||
      green->texture_uploads() != 1 || red->texture_uploads() != 1 || red->renders() != 1)
    return dx12_fail(2, "initial green and red atlases");
  auto* kept = atlas(*state, green, true);
  auto* spare = atlas(*state, red, true);
  if (!kept || !spare || kept == spare || !dx12_attach_resource_sentinel(*spare, released))
    return dx12_fail(3, "initial native atlas ownership");
  const auto pixels = state->pixels->rgba8;
  const auto history = *state->diagnostics;
  const auto writes = reuse_event_count(*state, Dx12CommandEventKind::descriptor_write);
  // allocations_this_frame counts new upload pages, not copies into a
  // retained page. A single staging slice starts at offset zero.
  const auto desc = spare->GetDesc();
  UINT64 slice = 0;
  state->device->GetCopyableFootprints(&desc, 0, 1, 0, nullptr, nullptr, nullptr, &slice);
  if (!slice || state->texture_uploads->stats().used_bytes <= slice)
    return dx12_fail(3, "expected both initial texture uploads");

  // Blue comes first but must not overwrite green's exact hit in the first slot.
  state->texture_renderer->glyph_native->command_api = &deny;
  const auto rejected = submit(*state, blue, green);
  state->texture_renderer->glyph_native->command_api = nullptr;
  const auto expected = dx12_error(E_ACCESSDENIED, "command list close");
  if (rejected || rejected.error().code != expected.code || rejected.error().message != expected.message ||
      deny.closes != 1 || FAILED(deny.native_close) || state->submitted || state->pending_fence_value ||
      reuse_event_count(*state, Dx12CommandEventKind::producer_execute) != 1)
    return dx12_fail(4, "real close not rejected before queue execution");
  if (reuse_event_count(*state, Dx12CommandEventKind::descriptor_write) != writes ||
      state->texture_uploads->stats().allocations_this_frame || state->texture_uploads->stats().used_bytes != slice)
    return dx12_fail(5, "expected one staged copy without new descriptors");
  if (released || atlas(*state, blue, false) != spare || atlas(*state, green, true) != kept)
    return dx12_fail(6, "unsubmitted overwrite was not staged privately on the spare atlas");
  if (blue->renders() || blue->texture_uploads() || blue->reuses() || green->reuses() ||
      !state->pixels || state->pixels->rgba8 != pixels || !state->diagnostics ||
      !diagnostic_same(&*state->diagnostics, history))
    return dx12_fail(7, "unsubmitted overwrite changed counters, pixels or diagnostics");

  // No COM pin: a release sentinel detects retirement even if the allocator
  // recycles the same native address. Only blue needs a new SRV and copy.
  for (unsigned step = 0; step != 2; ++step) {
    if (!submit(*state, blue, green) || !released || !centers(*state, 2, 1) ||
        !atlas(*state, blue, true) || atlas(*state, green, true) != kept ||
        reuse_event_count(*state, Dx12CommandEventKind::descriptor_write) != writes + 1 ||
        state->texture_uploads->stats().allocations_this_frame ||
        state->texture_uploads->stats().used_bytes != (step ? 0 : slice) ||
        blue->renders() != 1 || blue->texture_uploads() != 1 || blue->reuses() != step ||
        green->renders() != 1 || green->texture_uploads() != 1 || green->reuses() != 1 + step ||
        red->renders() != 1 || red->texture_uploads() != 1 || red->reuses() ||
        state->command_observation->overflowed() || !dx12_check_debug_errors(*state))
      return dx12_fail(8, "retry must replace the unpublished atlas once, then reuse both colors");
  }
  return 0;
}
