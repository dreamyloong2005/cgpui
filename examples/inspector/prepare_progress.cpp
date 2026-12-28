#include "prepare_progress.hpp"

#include "../component_lab/progress.hpp"
#include "cgpui/ui/window_runtime.hpp"

namespace inspector {
using namespace cgpui;

std::optional<devtools::LiveError> prepare_progress(WindowRuntime& runtime,
                                                   const EffectHandle& candidate) {
  struct Target {
    WindowRuntimeId id;
    Renderer* renderer;
    std::uint64_t generation;
  };
  std::vector<Target> targets;
  for (const auto& record : runtime.window_runtime_records()) {
    if (!record.active || !dynamic_cast<lab::Progress*>(runtime.find_view(record.root_view_id)))
      continue;
    if (!record.renderer) return devtools::LiveError{0, 0, "Missing window renderer"};
    targets.push_back({record.runtime_id, record.renderer, record.renderer->backend_info().device_generation});
  }
  if (targets.empty()) return devtools::LiveError{0, 0, "No active Progress window"};
  const auto current = [&](const Target& target) {
    const auto* record = runtime.window_runtime_record(target.id);
    return record && record->active && record->renderer == target.renderer &&
           record->renderer->backend_info().device_generation == target.generation;
  };
  const devtools::LiveError changed{0, 0, "Window or device changed during effect preparation"};
  for (const auto& target : targets) {
    if (!current(target)) return changed;
    if (auto result = target.renderer->prepare_effect(candidate); !result) {
      const auto backend = target.renderer->backend_info().backend;
      const auto label = backend == RendererBackend::dx12 ? "DX12" :
          backend == RendererBackend::vulkan ? "Vulkan" : backend == RendererBackend::metal ? "Metal" : "Renderer";
      return devtools::LiveError{0, 0, std::string(label) + " window " +
          std::to_string(target.id.value) + ": " + result.error().message};
    }
  }
  for (const auto& target : targets) if (!current(target)) return changed;
  return {};
}
} // namespace inspector
