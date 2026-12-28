// Opt-in only: trusted count, weighted and bars programs compiled from this directory.
#include "cases.hpp"
#include "probe_options.hpp"
#include "../support/offscreen_probe_window.hpp"
#ifdef _WIN32
#include "recovery.hpp"
#include "../support/win32_desktop_test_support.hpp"
#elif defined(__APPLE__)
#include "completion.hpp"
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

cgpui::ComputeProgram::Handle load(const char* path) {
  std::ifstream file(path, std::ios::binary | std::ios::ate);
  const std::streamoff length = file.tellg();
  if (length <= 0 || length > static_cast<std::streamoff>(cgpui::ComputeProgram::max_package_bytes)) return {};
  std::vector<std::byte> bytes(static_cast<std::size_t>(length));
  if (!file.seekg(0).read(reinterpret_cast<char*>(bytes.data()), length)) return {};
  auto program = cgpui::ComputeProgram::load(bytes);
  return ok(program) ? *program : nullptr;
}
} // namespace

int main(int argc, char** argv) {
  using namespace cgpui;
  const auto args = native_probe::probe_options(std::span{argv, static_cast<std::size_t>(argc)}.subspan(1), 3);
  if (!args) {
    std::cerr << "Expected lab_compute_probe dx12|vulkan count.cgcompute weighted.cgcompute bars.cgcompute "
                 "[--recovery | [--allow-software] [--wrong-target other.cgcompute]]\n"
                 "or lab_compute_probe metal count.cgcompute weighted.cgcompute bars.cgcompute "
                 "--wrong-target other.cgcompute\n";
    return 2;
  }
  const auto expected = args->backend;
  if (!ok(ComputePass::support(expected))) return 3;
  lab::compute::Programs programs;
  for (unsigned i = 0; i < programs.size(); ++i) {
    programs[i] = load(args->programs[i]);
  }
  const auto wrong = args->wrong_target ? load(args->wrong_target) : nullptr;
  if (!lab::compute::valid_programs(*args, programs, wrong)) {
    std::cerr << "S4 requires matching 64/32/128-thread packages; --wrong-target must omit this backend\n";
    return 4;
  }
#ifdef _WIN32
  cgpui_test::Win32DesktopTestLease desktop{cgpui_test::DesktopTestAccess::try_exclusive};
  if (!desktop.ready()) return 6;
  if (args->recovery) return lab::compute::recovery(expected, programs[0]) ? 0 : 5;
#else
  if (args->recovery) return 5;
#endif
#if defined(__APPLE__)
  lab::compute::Retirement audit{lab::scene3d::probe::mark_texture};
  lab::compute::CompletionAudit completion;
#else
  lab::compute::Retirement audit;
#endif
  const int status = native_probe::run_offscreen_probe(*args, "S4 compute", [&](Renderer& renderer, Size size) {
    return lab::compute::sequence(renderer, size, audit, programs, wrong);
  });
  if (status) return status;
  if (!audit.drained("closed")) return 11;
#if defined(__APPLE__)
  if (!completion.completed()) return 12;
#endif
  std::cout << "S4 compute: histogram, weighted sums, bars, budgets and retirement passed\n";
  return 0;
}
