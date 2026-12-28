#include "cases.hpp"
#include "fixture.hpp"
#include "metal_fixture.hpp"
#include "../compute/metal_fixture.hpp"
#include "../../src/renderer/metal/metal_graph_input_internal.hpp"
#include "../../src/renderer/metal/metal_mesh_reuse_internal.hpp"
#include "../../src/renderer/metal/metal_pass_plan_internal.hpp"

#include <algorithm>

namespace {
using namespace cgpui;
using namespace lab::graph;
using detail::MetalPassPlan;

template<class Pass>
struct Producer {
  std::weak_ptr<const Pass> snapshot;
  unsigned width, height, output;
};
struct Mesh {
  std::weak_ptr<const MeshPass> snapshot;
  unsigned width = 0, height = 0, color = 0;
  std::shared_ptr<std::atomic_bool> ready;
  bool render = false;
};
struct Frame {
  std::vector<Producer<ComputePass>> compute_targets;
  std::vector<Producer<ImageFilter>> filter_targets;
  std::vector<Mesh> mesh_targets;
};

int verify_inputs(const MetalPassPlan& plan) {
  Frame frame;
  for (const auto& job : plan.computes.requests()) frame.compute_targets.push_back({job,32,32,11});
  for (const auto& filter : plan.filters.requests()) frame.filter_targets.push_back({filter,32,32,12});
  const auto requests = plan.meshes.requests();
  for (unsigned i = 0; i < requests.size(); ++i)
    frame.mesh_targets.push_back({requests[i],32,32,20 + i,std::make_shared<std::atomic_bool>(true)});

  for (unsigned i = 0; i < requests.size(); ++i) {
    const auto& mesh = *requests[i];
    const auto input = [&] { return detail::metal_graph_input(frame, mesh, i); };
    if (!mesh.sampled()) { CHECK(!input()); continue; }
    if (mesh.compute_input) CHECK(input() == 11);
    if (mesh.filter_input) CHECK(input() == 12);
    if (mesh.mesh_input) {
      const auto parent = std::ranges::find(requests, mesh.mesh_input) - requests.begin();
      CHECK(parent < i && input() == 20 + parent);
      auto& slot = frame.mesh_targets[parent];
      slot.width = 33;
      CHECK(!input());
      slot.width = 32;
      slot.snapshot = requests[i];
      CHECK(!input());
      slot.snapshot = mesh.mesh_input;
      // A future producer with the expected identity cannot satisfy this edge.
      std::swap(slot, frame.mesh_targets[i]);
      CHECK(!input());
      std::swap(slot, frame.mesh_targets[i]);
    }
    const auto saved = frame.mesh_targets[i].color;
    frame.mesh_targets[i].color = input();
    CHECK(!input()); // no feedback even when identities differ
    frame.mesh_targets[i].color = saved;
  }
  std::vector<Mesh> next;
  detail::metal_assign_mesh_targets(frame.mesh_targets, requests, next);
  for (unsigned i = 0; i < requests.size(); ++i) {
    CHECK(next[i].color == 20 + i && next[i].render == requests[i]->sampled());
    CHECK(bool(next[i].ready) == !requests[i]->sampled());
  }
  return 0;
}

int permutations(const Programs& programs, bool mixed) {
  const auto row = record(programs, mixed);
  for (const auto& item : row) CHECK(item.pass);
  const auto compute = row[mixed ? 3 : 2].pass->compute_input;
  const auto filter = row[3].pass->filter_input;
  CHECK(compute && bool(filter) == !mixed);
  std::array order{0,1,2,3};
  unsigned cases = 0;
  do {
    MetalPassPlan plan;
    if (cases % 2) {
      CHECK(plan.add(compute));
      if (filter) CHECK(plan.add(filter));
    }
    for (auto i : order) CHECK(plan.add(row[i].pass));
    for (auto i : order) CHECK(plan.add(row[i].pass));
    CHECK(plan.add(compute));
    if (filter) CHECK(plan.add(filter));
    CHECK(plan.meshes.count == 4 && plan.meshes.pixels == 4096);
    CHECK(plan.filters.count == (mixed ? 0u : 1u) && plan.computes.count == 1 && plan.inputs == 129);
    CHECK(plan.validate_limits(128, 516) && !plan.validate_limits(127, 516) && !plan.validate_limits(128, 515));
    CHECK(!verify_inputs(plan));
    CHECK(rejects(plan.add(MeshPass::create(quad(programs.tint)).value()), "mesh target budget"));
    ++cases;
  } while (std::ranges::next_permutation(order).found);
  CHECK(cases == 24 && !compute->dispatches() && (!filter || !filter->renders()));
  for (const auto& item : row) CHECK(!item.pass->renders() && !item.pass->reuses());
  return 0;
}

int limits(const Programs& programs) {
  const auto row = record(programs, false);
  const auto first = row[2].pass, filtered = row[3].pass;
  CHECK(first && filtered);
  const auto make = [&](unsigned width, unsigned height, unsigned n) {
    const std::vector<std::uint32_t> values(n);
    return ComputePass::create({width,height,programs.bars,values,8}).value();
  };
  MetalPassPlan jobs, inputs, pixels, meshes, filters;
  for (int i = 0; i < 4; ++i) {
    CHECK(jobs.add(make(32,32,1)));
    CHECK(filters.add(ImageFilter::create(1,1,std::array<std::uint8_t,4>{}).value()));
  }
  CHECK(!jobs.validate_limits(128, 31) && jobs.validate_limits(128, 32));
  CHECK(rejects(jobs.add(first), "compute target budget"));
  CHECK(rejects(filters.add(filtered), "filter target budget"));
  CHECK(inputs.add(make(32,32,ComputePass::max_inputs)));
  CHECK(rejects(inputs.add(first), "compute target budget"));
  CHECK(pixels.add(make(2048,2048,1)));
  CHECK(rejects(pixels.add(first), "compute target budget"));
  CHECK(meshes.add(MeshPass::create(quad(programs.tint,2048,2048)).value()));
  CHECK(rejects(meshes.add(first), "mesh target budget"));
  return 0;
}

int wrong_targets(Programs programs, int stage) {
  if (stage == 3) programs.tint = MeshProgram::load(mesh_fixture::package()).value();
  if (stage == 4) programs.bars = compute_fixture::program(128);
  if (stage == 5) programs.copy = RenderGraph::load_mesh(package()).value();
  const auto row = record(programs, true);
  const auto consumer = row[stage == 3 ? 0 : 1].pass;
  CHECK(consumer && consumer->mesh_input && !consumer->program->metal_fragment().empty());
  MetalPassPlan plan;
  const auto ok = plan.add(consumer);
  CHECK(!ok && ok.error().code == ErrorCode::unsupported_platform);
  CHECK(ok.error().message == (stage == 4 ? "Missing Metal compute target" : "Missing Metal mesh target"));
  CHECK(!consumer->renders() && !consumer->mesh_input->renders());
  return 0;
}
} // namespace

int main() {
  const Programs programs{ComputeProgram::load(compute_fixture::metal_package(128)).value(),
      MeshProgram::load(mesh_fixture::metal_package()).value(),
      RenderGraph::load_mesh(metal_package()).value(), RenderGraph::load_mesh(metal_package(true)).value()};
  for (bool mixed : {false, true}) CHECK(!permutations(programs, mixed));
  CHECK(!limits(programs));
  for (int stage : {3,4,5}) CHECK(!wrong_targets(programs, stage));
  return 0;
}
