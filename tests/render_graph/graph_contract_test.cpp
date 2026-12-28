#include "fixture.hpp"
#include "../../src/renderer/mesh_submission_internal.hpp"

int main() {
  using namespace cgpui;
  using namespace lab::graph;
  CHECK(!RenderGraph::load_mesh(mesh_fixture::package()) && !MeshProgram::load(package()));
  for (unsigned fault = 1; fault <= 11; ++fault) CHECK(!RenderGraph::load_mesh(package(fault)));
  const auto program = RenderGraph::load_mesh(package()).value();
  const auto plain = MeshProgram::load(mesh_fixture::package()).value();
  CHECK(program->sampled() && !plain->sampled() && !MeshPass::create(quad(program)));
  RenderGraph graph, other;
  const auto out = *graph.image(), src = *graph.image(), alt = *graph.image(), foreign = *other.image();
  CHECK(rejects(graph.declare_pass({out, out}), "alias"));
  CHECK(rejects(graph.declare_pass({out, foreign}), "foreign"));
  CHECK(rejects(graph.declare_pass({foreign}), "foreign"));
  CHECK(rejects(graph.declare_pass({{}}), "expired"));
  auto write = graph.declare_pass({out, src}).value();
  CHECK(rejects(graph.declare_pass({out}), "writer"));
  CHECK(rejects(write.draw(out, alt, quad(program)), "undeclared read"));
  CHECK(rejects(write.draw(alt, src, quad(program)), "undeclared write"));
  CHECK(rejects(write.draw(out, foreign, quad(program)), "foreign"));
  CHECK(rejects(write.dispatch(out, job()), "missing input"));
  CHECK(rejects(write.draw(out, src, quad(plain)), "sampled"));
  auto bad = quad(program);
  bad.indices = {};
  CHECK(rejects(write.draw(out, src, bad), "triangles"));
  CHECK(write.draw(out, src, quad(program)));
  CHECK(rejects(write.draw(out, src, quad(program)), "already recorded"));
  CHECK(rejects(graph.compile(out), "missing writer"));
  auto root = *graph.declare_pass({src});
  CHECK(!root.filter(src, {}) && !root.dispatch(src, {}) && !root.draw(src, {}));
  CHECK(rejects(root.draw(src, alt, quad(program)), "undeclared read"));
  CHECK(root.dispatch(src, job()));
  CHECK(rejects(graph.compile(src), "mesh outputs"));
  CHECK(rejects(graph.compile(std::array{out,out}), "duplicate"));
  CHECK(rejects(graph.compile(out), "unreferenced"));
  CHECK(graph.declare_pass({alt, out})->draw(alt, out, quad(program)));
  CHECK(rejects(graph.compile(foreign), "foreign"));
  const auto result = graph.compile(std::array{alt,out});
  CHECK(result && result->size() == 2 && (*result)[0]->mesh_input == result->back());
  const auto chain = detail::mesh_chain(result->front());
  CHECK(chain.ordered().size() == 2 && chain.ordered().front() == result->back() && chain.compute);
  CHECK(out.expired() && alt.expired() && !foreign.expired());
  CHECK(rejects(root.dispatch(src, job()), "expired") && rejects(graph.compile(alt), "expired"));
  const auto fresh = *graph.image();
  CHECK(rejects(graph.declare_pass({fresh, src}), "expired"));
  auto next = *graph.declare_pass({fresh});
  CHECK(rejects(next.draw(fresh, result->front()), "standalone"));
  graph.reset();
  CHECK(fresh.expired() && rejects(next.dispatch(fresh, job()), "expired"));
  CHECK(!chain.compute->dispatches() && !result->front()->renders());
  return 0;
}
