// Diagnostic and timeline contracts only. The native probe exercises prepare_effect.
#include "shader_rejection.hpp"
#include "../../examples/inspector/timeline.hpp"
#include "cgpui/devtools/live_config.hpp"

#include <string>

namespace {
using namespace cgpui;
using namespace shader_probe;
using inspector::Commit;
using inspector::Reload;
constexpr WindowRuntimeId root{11}, other{27};

bool target_errors() {
  struct Case { RendererBackend backend; const char* label; const char* reason; };
  constexpr Case cases[]{
      {RendererBackend::dx12, "DX12", "Rectangle effect has no DXIL target"},
      {RendererBackend::vulkan, "Vulkan", "Rectangle effect has no SPIR-V target"},
      {RendererBackend::metal, "Metal", "Rectangle effect package has no Metal target"}};
  for (const auto& item : cases) {
    const auto matches = [&](std::string message) {
      return expected_rejection(true, {0, 0, message}, item.backend, root, other);
    };
    const auto suffix = std::string(": ") + item.reason;
    const auto prefix = std::string(item.label) + " window ";
    const auto error = prefix + "11" + suffix;
    if (!matches(error) || !matches(prefix + "27" + suffix) ||
        matches(prefix + "0" + suffix) || matches(prefix + "28" + suffix) ||
        matches(prefix + "011" + suffix) || matches(prefix + "11: Missing window renderer") ||
        matches("prefix " + error) || matches(error + "\n") || matches(item.reason)) return false;
    for (const auto& wrong : cases) {
      if (item.backend == wrong.backend) continue;
      if (matches(prefix + "11: " + wrong.reason) ||
          matches(std::string(wrong.label) + " window 11" + suffix)) return false;
    }
    const devtools::LiveError missing{0, 0, error};
    if (expected_rejection(true, missing, RendererBackend::unknown, root, other) ||
        expected_rejection(true, missing, item.backend, root, {}) ||
        expected_rejection(true, missing, item.backend, root, root)) return false;
  }
  return true;
}

bool coordinates_and_reload() {
  constexpr auto backend = RendererBackend::dx12;
  for (bool target : {false, true}) {
    for (unsigned line : {0u, 1u, 2u}) for (unsigned column : {0u, 14u, 36u}) {
      const bool expected = target ? !line && !column : line == 1 && column == 36;
      const devtools::LiveError error{line, column, target ?
          "DX12 window 11: Rectangle effect has no DXIL target" : "color.slang: syntax error"};
      if (expected_rejection(target, error, backend, root, other) != expected ||
          rejected_reload(target, Reload{Commit::rejected, 4, 3, line, column}) != expected) return false;
    }
    const unsigned line = target ? 0 : 1, column = target ? 0 : 36;
    for (const auto result : {Commit::applied, Commit::unchanged, Commit::stale})
      if (rejected_reload(target, {result, 4, 3, line, column})) return false;
    if (rejected_reload(target, {Commit::rejected, 4, 4, line, column}) ||
        rejected_reload(target, {Commit::rejected, 3, 3, line, column}) ||
        rejected_reload(target, {Commit::rejected, 5, 3, line, column})) return false;
  }
  for (const char* message : {"wrapper.slang: syntax error", "color.slang: internal failure",
                              "color.slang: ", "syntax error", "prefix color.slang: syntax error"})
    if (expected_rejection(false, {1, 36, message}, backend, root, other)) return false;
  return expected_rejection(false, {1, 36, "color.slang: error 20002: syntax error."}, backend, root, other);
}
} // namespace

int main() { return target_errors() && coordinates_and_reload() ? 0 : 1; }
