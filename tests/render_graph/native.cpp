// Opt-in only: trusted, offline-compiled S4, S3 and S5 programs.
#include "cases.hpp"
#include "probe_options.hpp"
#include "../support/offscreen_probe_window.hpp"
#include "cgpui/renderer/compute_pass.hpp"
#include "cgpui/renderer/image_filter.hpp"
#include "cgpui/renderer/render_graph.hpp"
#ifdef _WIN32
#include "recovery.hpp"
#include "../support/win32_desktop_test_support.hpp"
#elif defined(__APPLE__)
#include "../compute/completion.hpp"
#endif

#include <fstream>
#include <iostream>
#include <vector>

namespace {
bool ok(const auto& result) {
  if (!result) std::cerr << result.error().message << '\n';
  return bool(result);
}

template<class Program>
typename Program::Handle load(const char* path, auto loader) {
  std::ifstream file(path, std::ios::binary | std::ios::ate);
  const std::streamoff length = file.tellg();
  if (length <= 0 || length > static_cast<std::streamoff>(Program::max_package_bytes)) {
    std::cerr << "Unreadable or invalid package size: " << path << '\n';
    return {};
  }
  std::vector<std::byte> bytes(static_cast<std::size_t>(length));
  if (!file.seekg(0).read(reinterpret_cast<char*>(bytes.data()), length)) return {};
  auto program = loader(bytes);
  return ok(program) ? *program : nullptr;
}
} // namespace

int main(int argc, char** argv) {
  using namespace cgpui;
  const auto options = lab::graph::graph_options(std::span{argv, static_cast<std::size_t>(argc)}.subspan(1));
  if (!options) {
    std::cerr << "Expected lab_graph_probe dx12|vulkan bars.cgcompute tint.cgmesh copy.cggraph swap.cggraph"
                 " [--recovery|--reject-target [--allow-software]|--allow-software]\n"
                 "or lab_graph_probe metal bars.cgcompute tint.cgmesh copy.cggraph swap.cggraph [--reject-target]\n";
    return 2;
  }
  const auto& args = options->probe;
  const auto expected = args.backend;
  if (!ok(ComputePass::support(expected)) || !ok(MeshPass::support(expected)) ||
      !ok(ImageFilter::support(expected))) return 3;
  const lab::graph::Programs programs{
      .bars = load<ComputeProgram>(args.programs[0], ComputeProgram::load),
      .tint = load<MeshProgram>(args.programs[1], MeshProgram::load),
      .copy = load<MeshProgram>(args.programs[2], RenderGraph::load_mesh),
      .swap = load<MeshProgram>(args.programs[3], RenderGraph::load_mesh)};
  const auto kind = lab::graph::classify(programs, expected);
  const bool partial = kind != lab::graph::ProgramSet::complete;
  if (kind == lab::graph::ProgramSet::invalid || partial != options->reject) {
    std::cerr << "Expected bars (128 threads), plain tint and distinct sampled mesh programs;"
                 " only --reject-target requires exactly one nonmatching bars, tint or copy\n";
    return 4;
  }
#ifdef _WIN32
  cgpui_test::Win32DesktopTestLease desktop{cgpui_test::DesktopTestAccess::try_exclusive};
  if (!desktop.ready()) return 6;
  if (args.recovery) return lab::graph::recovery(expected, programs.bars, programs.copy, programs.swap) ? 0 : 5;
#else
  if (args.recovery) return 5;
#endif
  lab::graph::Retirement audit;
#if defined(__APPLE__)
  using Audit = lab::compute::CompletionAudit;
  Audit completion{options->reject ? Audit::Workload::rejected_graph : Audit::Workload::graph};
#endif
  const int status = native_probe::run_offscreen_probe(args, "S5 render graph", [&](Renderer& renderer, Size size) {
    if (options->reject) return lab::graph::reject_target(renderer, programs);
    return lab::graph::sequence(renderer, size, audit, programs);
  });
  if (status) return status == 10 && options->reject ? 12 : status;
  if (options->reject ? !audit.unused() : !audit.drained("closed")) return 11;
#if defined(__APPLE__)
  if (!completion.completed()) return 13;
#endif
  if (options->reject) return 0;
  std::cout << "S5 graph: compute, filter, mesh dependencies, budgets and retirement passed\n";
  return 0;
}
