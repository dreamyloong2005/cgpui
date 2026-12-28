// Explicit opt-in: requires trusted packages made from tint.slang and swap.slang.
#include "cases.hpp"
#include "probe_options.hpp"
#include "../support/offscreen_probe_window.hpp"
#ifdef _WIN32
#include "recovery.hpp"
#include "../support/win32_desktop_test_support.hpp"
#elif defined(__APPLE__)
#include "../scene3d/image_audit.hpp"
#endif

#include <fstream>
#include <iostream>
#include <vector>

namespace {
bool ok(const auto& result) {
  if (!result) std::cerr << result.error().message << '\n';
  return bool(result);
}

cgpui::MeshProgram::Handle load(const char* path) {
  std::ifstream file(path, std::ios::binary | std::ios::ate);
  const std::streamoff length = file.tellg();
  if (length <= 0 || length > static_cast<std::streamoff>(cgpui::MeshProgram::max_package_bytes)) return {};
  std::vector<std::byte> bytes(static_cast<std::size_t>(length));
  if (!file.seekg(0).read(reinterpret_cast<char*>(bytes.data()), length)) return {};
  auto program = cgpui::MeshProgram::load(bytes);
  return ok(program) ? *program : nullptr;
}
} // namespace

int main(int argc, char** argv) {
  using namespace cgpui;
  const auto args = native_probe::probe_options(std::span{argv, static_cast<std::size_t>(argc)}.subspan(1), 2);
  if (!args) {
    std::cerr << "Expected lab_mesh_probe dx12|vulkan tint.cgmesh swap.cgmesh "
                 "[--recovery | [--allow-software] [--wrong-target other.cgmesh]]\n"
                 "or lab_mesh_probe metal tint.cgmesh swap.cgmesh --wrong-target other.cgmesh\n";
    return 2;
  }
  const auto expected = args->backend;
  if (!ok(MeshPass::support(expected))) return 3;
  const auto tint = load(args->programs[0]), swap = load(args->programs[1]);
  const auto wrong = args->wrong_target ? load(args->wrong_target) : nullptr;
  if (!lab::meshes::has_target(tint, expected) || !lab::meshes::has_target(swap, expected) ||
      (args->wrong_target && (!wrong || lab::meshes::has_target(wrong, expected)))) {
    std::cerr << "S3 probe requires two matching packages and a nonmatching --wrong-target package\n";
    return 4;
  }
#ifdef _WIN32
  cgpui_test::Win32DesktopTestLease desktop{cgpui_test::DesktopTestAccess::try_exclusive};
  if (!desktop.ready()) return 6;
  if (args->recovery) return lab::meshes::recovery(expected, tint) ? 0 : 5;
#else
  if (args->recovery) return 5;
#endif
#if defined(__APPLE__)
  lab::meshes::Retirement audit{"mesh", {"color","depth"}, lab::scene3d::probe::mark_texture};
#else
  lab::meshes::Retirement audit{"mesh", {"color","depth"}};
#endif
  const int status = native_probe::run_offscreen_probe(*args, "S3 mesh", [&](Renderer& renderer, Size size) {
    return lab::meshes::sequence(renderer, size, audit, tint, swap, wrong);
  });
  if (status) return status;
  if (!audit.drained("closed")) return 11;
  std::cout << "S3 mesh: vertex and fragment programs, depth, ranges, blend, UI clip and reuse passed\n";
  return 0;
}
