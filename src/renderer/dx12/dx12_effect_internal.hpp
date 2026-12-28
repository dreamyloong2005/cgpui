#pragma once

#include "dx12_native_internal.hpp"
#include <memory>

namespace cgpui {
struct Dx12State;
struct EffectGeometry;
class EffectProgram;

struct Dx12EffectPipeline {
  std::weak_ptr<const EffectProgram> program;
  Dx12Ptr<ID3D12PipelineState> pipeline;
};

Result<void> dx12_record_effect(Dx12State&, const EffectGeometry&);
Result<void> dx12_prepare_effect(Dx12State&, const std::shared_ptr<const EffectProgram>&);

} // namespace cgpui
