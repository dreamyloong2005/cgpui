#include "shader_rejection.hpp"
#include "../../examples/inspector/timeline.hpp"
#include "cgpui/devtools/live_config.hpp"

#include <string>

namespace shader_probe {
namespace {
using namespace cgpui;

bool location(bool reject_target, std::size_t line, std::size_t column) {
  // The fixed H2 edit leaves a semicolon after "return c + " on line 1.
  return reject_target ? !line && !column : line == 1 && column == 36;
}

// Match the entire prepare_progress diagnostic, not just a backend token:
// a load error, a stale window or a driver failure is not this test case.
bool missing_target(const std::string& message, RendererBackend backend, WindowRuntimeId id) {
  const auto window = " window " + std::to_string(id.value) + ": ";
  if (backend == RendererBackend::dx12)
    return message == "DX12" + window + "Rectangle effect has no DXIL target";
  if (backend == RendererBackend::vulkan)
    return message == "Vulkan" + window + "Rectangle effect has no SPIR-V target";
  if (backend == RendererBackend::metal)
    return message == "Metal" + window + "Rectangle effect package has no Metal target";
  return false;
}
} // namespace

bool expected_rejection(bool reject_target, const devtools::LiveError& error, RendererBackend backend,
                        WindowRuntimeId root, WindowRuntimeId other) {
  if (!location(reject_target, error.line, error.column)) return false;
  if (!reject_target)
    return error.message.starts_with("color.slang: ") &&
           (error.message.contains("syntax error") || error.message.contains("unexpected token") ||
            error.message.contains("expected expression"));
  return root.value && other.value && root != other &&
         (missing_target(error.message, backend, root) || missing_target(error.message, backend, other));
}

bool rejected_reload(bool reject_target, const inspector::Reload& reload) {
  return reload.result == inspector::Commit::rejected && reload.attempted == 4 && reload.active == 3 &&
         location(reject_target, reload.line, reload.column);
}

} // namespace shader_probe
