#include "probe_options.hpp"
#include "fixture.hpp"
#include "metal_fixture.hpp"
#include "../compute/metal_fixture.hpp"

#include <initializer_list>
#include <string_view>

namespace {
auto parse(std::initializer_list<const char*> args) {
  return lab::graph::graph_options({args.begin(), args.size()});
}
} // namespace

int main() {
  using namespace cgpui;
  using namespace lab::graph;
  using enum ProgramSet;
  const auto mac = parse({"metal", "bars", "tint", "copy", "swap"});
  CHECK(mac && mac->probe.backend == RendererBackend::metal && !mac->probe.software && !mac->reject);
  CHECK(mac->probe.programs.size() == 4 && std::string_view(mac->probe.programs[3]) == "swap");
  const auto reject = parse({"metal", "a", "b", "c", "d", "--reject-target"});
  CHECK(reject && reject->reject && !reject->probe.software && !reject->probe.recovery);
  CHECK(!parse({"metal", "a", "b", "c", "d", "--reject-target", "--allow-software"}));
  CHECK(!parse({"metal", "a", "b", "c", "d", "--allow-software"}));
  CHECK(!parse({"metal", "a", "b", "c", "d", "--recovery"}));
  CHECK(!parse({"metal", "a", "b", "c", "--reject-target"}));
  CHECK(!parse({"auto", "a", "b", "c", "d"}));
  for (auto backend : {"dx12", "vulkan"}) {
    const auto software = parse({backend, "a", "b", "c", "d", "--reject-target", "--allow-software"});
    const auto recovery = parse({backend, "a", "b", "c", "d", "--recovery"});
    CHECK(software && software->reject && software->probe.software && !software->probe.recovery);
    CHECK(recovery && recovery->probe.recovery && !recovery->reject && !recovery->probe.software);
    CHECK(!parse({backend, "a", "b", "c", "d", "--reject-target", "--recovery"}));
    CHECK(!parse({backend, "a", "b", "c", "d", "--recovery", "--allow-software"}));
  }

  const auto bars = ComputeProgram::load(compute_fixture::metal_package(128)).value();
  const auto tint = MeshProgram::load(mesh_fixture::metal_package()).value();
  const auto copy = RenderGraph::load_mesh(metal_package()).value();
  const auto swap = RenderGraph::load_mesh(metal_package(true)).value();
  const auto other_bars = compute_fixture::program(128);
  const auto other_tint = MeshProgram::load(mesh_fixture::package()).value();
  const auto other_copy = RenderGraph::load_mesh(package()).value();
  const auto apple = [](const Programs& programs) { return classify(programs, RendererBackend::metal); };
  CHECK(apple({bars, tint, copy, swap}) == complete);
  CHECK(apple({bars, other_tint, copy, swap}) == missing_tint);
  CHECK(apple({other_bars, tint, copy, swap}) == missing_bars);
  CHECK(apple({bars, tint, other_copy, swap}) == missing_copy);
  CHECK(apple({other_bars, tint, other_copy, swap}) == invalid);
  CHECK(apple({bars, tint, copy, other_copy}) == invalid);
  CHECK(apple({bars, tint, copy, copy}) == invalid);
  CHECK(apple({bars, copy, tint, swap}) == invalid);
  CHECK(apple({compute_fixture::program(64), tint, copy, swap}) == invalid);
  CHECK(apple({bars, nullptr, copy, swap}) == invalid);
  for (const auto backend : {RendererBackend::dx12, RendererBackend::vulkan}) {
    CHECK(classify({other_bars, other_tint, copy, other_copy}, backend) == missing_copy);
    CHECK(classify({other_bars, other_tint, other_copy, other_copy}, backend) == invalid);
  }
  return 0;
}
