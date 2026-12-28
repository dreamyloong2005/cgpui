#include "dx12_effect_internal.hpp"
#include "dx12_frame_internal.hpp"
#include "dx12_indexed_draw_internal.hpp"
#include "dx12_operation_internal.hpp"
#include "dx12_pipeline_state_internal.hpp"

#include <algorithm>
#include <cstddef>

namespace cgpui {
namespace {

Result<void> require_dxil(const EffectHandle& program) {
  if (!program) return std::unexpected(Error{ErrorCode::invalid_argument, "Empty effect"});
  if (program->dxil_vertex().empty())
    return std::unexpected(Error{ErrorCode::unsupported_platform, "Rectangle effect has no DXIL target"});
  return {};
}

Result<ID3D12PipelineState*> pipeline_for(Dx12State& state, const EffectHandle& program) {
  auto& cache = state.effect_pipelines;
  for (const auto& p : cache)
    if (p.program.lock() == program) return p.pipeline.Get();

  constexpr auto xy = DXGI_FORMAT_R32G32_FLOAT;
  constexpr auto xyzw = DXGI_FORMAT_R32G32B32A32_FLOAT;
  D3D12_INPUT_ELEMENT_DESC inputs[12]{
      {"POSITION", 0, xy, 0, offsetof(EffectVertex, position)},
      {"LOCAL", 0, xy, 0, offsetof(EffectVertex, uv)},
      {"INFO", 0, xyzw, 0, offsetof(EffectVertex, info)},
      {"OPACITY", 0, DXGI_FORMAT_R32_FLOAT, 0, offsetof(EffectVertex, opacity)}};
  for (UINT i = 0; i < 8; ++i)
    inputs[i + 4] = {"PARAM", i, xyzw, 0, UINT(offsetof(EffectVertex, params)) + 16 * i};
  auto pipeline = dx12_pipeline_defaults(state.root_signature.Get());
  const auto vs = program->dxil_vertex();
  const auto ps = program->dxil_fragment();
  pipeline.VS = {vs.data(), vs.size_bytes()};
  pipeline.PS = {ps.data(), ps.size_bytes()};
  pipeline.InputLayout = {inputs, 12};
  Dx12Ptr<ID3D12PipelineState> native;
  const HRESULT result = state.device->CreateGraphicsPipelineState(&pipeline, IID_PPV_ARGS(&native));
  if (FAILED(result)) return std::unexpected(dx12_error(result, "custom rectangle pipeline"));
  if (auto debug = dx12_check_debug_errors(state); !debug) return std::unexpected(debug.error());
  cache.push_back({program, std::move(native)});
  return cache.back().pipeline.Get();
}
} // namespace

Result<void> dx12_prepare_effect(Dx12State& state, const EffectHandle& program) {
  Dx12OperationGuard operation(state);
  if (auto ok = require_dxil(program); !ok) return ok;
  if (state.frame_active || state.recovery_pending || state.failed || !state.device || !state.root_signature)
    return std::unexpected(Error{ErrorCode::frame_not_ready, "DX12 effect device is not ready"});
  // A previous submission can still be in flight. Only recording retires old PSOs.
  auto pipeline = pipeline_for(state, program);
  if (!pipeline) return std::unexpected(pipeline.error());
  return {};
}

void Dx12Frame::draw_effect(const EffectDraw& effect) {
  if (!effect.program) return RenderFrame::draw_effect(effect);
  Dx12OperationGuard operation(*state_);
  if (released_ || error_) return;
  if (auto ok = require_dxil(effect.program); !ok) {
    error_ = ok.error();
    return;
  }
  auto geometry = build_effect_geometry(effect, state_->scale);
  if (!geometry) {
    error_ = geometry.error();
    return;
  }
  draws_.push_back({std::move(*geometry), RendererPrimitiveKind::effect, command_count_++});
}

Result<void> dx12_record_effect(Dx12State& state, const EffectGeometry& geometry) {
  if (geometry.draws.empty()) return {};
  // Recording follows the preceding fence; all current draws retain their programs.
  std::erase_if(state.effect_pipelines, [](const auto& p) { return p.program.expired(); });
  auto pipeline = pipeline_for(state, geometry.program);
  if (!pipeline) return std::unexpected(pipeline.error());
  return dx12_record_indexed_draw(state, **pipeline,
      std::as_bytes(std::span{geometry.vertices}), sizeof(EffectVertex), geometry.indices, geometry.draws);
}

} // namespace cgpui
