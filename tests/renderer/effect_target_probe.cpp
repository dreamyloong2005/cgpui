// Opt in with two trusted, offline-built packages. Never send CPU fixtures to the GPU.
#include "effect_target_sequence.hpp"
#include "../support/native_probe_surface.hpp"
#include "cgpui/platform/platform_application.hpp"
#include "cgpui/renderer/renderer_backend.hpp"

#if defined(_WIN32)
#include "../support/win32_desktop_test_support.hpp"
#endif

#include <fstream>
#include <iostream>
#include <string_view>
#include <vector>

namespace {
using namespace cgpui;

bool ok(const auto& result) {
  if (!result) std::cerr << result.error().message << '\n';
  return bool(result);
}

EffectHandle load(const char* path) {
  std::ifstream file(path, std::ios::binary | std::ios::ate);
  const std::streamoff length = file.tellg();
  if (length <= 0 || length > static_cast<std::streamoff>(EffectProgram::max_package_bytes)) return {};
  std::vector<std::byte> bytes(static_cast<std::size_t>(length));
  if (!file.seekg(0).read(reinterpret_cast<char*>(bytes.data()), length)) return {};
  const auto effect = EffectProgram::load(bytes);
  return ok(effect) ? *effect : nullptr;
}

std::string_view targets(const EffectProgram& program) {
  if (!program.metal_vertex().empty()) return "metal";
  if (program.dxil_vertex().empty()) return "vulkan";
  return program.spirv_vertex().empty() ? "dx12" : "dx12+vulkan";
}

decltype(&create_renderer) factory(std::string_view name) {
#if defined(_WIN32)
  if (name == "dx12") return create_dx12_renderer;
#endif
#if defined(_WIN32) || defined(__linux__)
  if (name == "vulkan") return create_vulkan_renderer;
#elif defined(__APPLE__)
  if (name == "metal") return create_renderer;
#endif
  return nullptr;
}
} // namespace

int main(int argc, char** argv) {
  using namespace cgpui;
  const std::string_view requested = argc == 4 ? argv[1] : "";
  const auto create = factory(requested);
  if (!create) {
    std::cerr << "Expected a native lab_effect_target_probe dx12|vulkan|metal progress.cgeffect wrong.cgeffect\n";
    return 2;
  }
  const auto good = load(argv[2]), wrong = load(argv[3]);
  if (!good || !wrong || targets(*good) != requested || targets(*wrong).contains(requested)) {
    std::cerr << "Expected matching single-target progress and a valid package missing that target\n";
    return 3;
  }
#if defined(_WIN32)
  cgpui_test::Win32DesktopTestLease desktop{cgpui_test::DesktopTestAccess::try_exclusive};
  if (!desktop.ready()) return 6;
#endif
  auto app = create_platform_application();
  if (!ok(app)) return 4;
  auto window = (*app)->create_window({.title = "S1 effect target probe", .size = {320, 200}},
                                      [](const PlatformEvent&) {});
  if (!ok(window)) return 5;
  const auto state = (*window)->state();
  const auto handle = (*window)->native_surface();
  const auto surface = native_probe::system_of(handle);
  if (surface.empty() || (surface == "cocoa") != (requested == "metal") || !(state.scale.value > 0)) return 7;
  auto renderer = create({.native_surface = handle, .framebuffer_size = state.framebuffer_size, .scale = state.scale});
  if (!ok(renderer) || !*renderer) return 8;
  const auto info = (*renderer)->backend_info();
  const auto actual = native_probe::backend_name(info.backend);
  std::cout << "surface=" << surface << " requested=" << requested << " actual=" << actual
            << " wrong=" << targets(*wrong) << " adapter=" << info.adapter_name
            << " vendor=" << info.vendor_id << " generation=" << info.device_generation
            << " software=" << info.software_adapter << " fallback=" << info.fallback_reason << '\n';
  if (actual != requested || info.adapter_name.empty() || info.software_adapter ||
      !info.fallback_reason.empty() || !(*renderer)->effect_support().supported) return 9;
  const auto [w, h] = state.framebuffer_size;
  return cgpui_test::verify_effect_targets(**renderer, {w / state.scale.value, h / state.scale.value},
                                            good, wrong) ? 0 : 10;
}
