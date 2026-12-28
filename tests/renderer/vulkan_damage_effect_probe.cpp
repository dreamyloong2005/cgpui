#include <cstdio>

#if defined(_WIN32)
#include "vulkan_damage_layers_test_support.hpp"
#include <fstream>
#include <vector>

// Opt-in only. Use the trusted, offline-built progress shader, never the
// container-shaped CPU fixture or a runtime compiler in the renderer suite.
int main(int argc, char** argv) {
  if (argc != 2) {
    std::fputs("usage: lab_vulkan_damage_effect <trusted-progress.cgeffect>\n", stderr);
    return 2;
  }
  std::ifstream input(argv[1], std::ios::binary | std::ios::ate);
  const auto size = input.tellg();
  if (!input || size <= 0 || size > std::streamoff(cgpui::EffectProgram::max_package_bytes)) return 2;
  std::vector<std::byte> bytes(static_cast<std::size_t>(size));
  if (!input.seekg(0).read(reinterpret_cast<char*>(bytes.data()), size)) return 2;
  const auto program = cgpui::EffectProgram::load(bytes);
  if (!program || !*program) return 2;
  return cgpui_test::verify_damage_backdrops(*program);
}
#else
int main() {
  std::fputs("lab_vulkan_damage_effect requires native Windows Vulkan\n", stderr);
  return 2;
}
#endif
