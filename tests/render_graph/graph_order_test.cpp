#include "fixture.hpp"
#include "../../src/renderer/mesh_submission_internal.hpp"
#include "cgpui/renderer/image_filter.hpp"

int main() {
  using namespace cgpui;
  using namespace lab::graph;
  RenderGraph graph;
  auto program = RenderGraph::load_mesh(package()).value();
  std::array<GraphImage, RenderGraph::max_images> ids{};
  for (auto& id : ids) id = *graph.image();
  CHECK(rejects(graph.image(), "limit"));
  CHECK(rejects(graph.compile(std::span<const GraphImage>{}), "1..4"));
  CHECK(rejects(graph.compile(ids), "1..4"));
  for (unsigned i = 0; i < ids.size(); ++i) {
    auto input = ids[(i+1) % ids.size()];
    CHECK(graph.declare_pass({ids[i],input})->draw(ids[i], input, quad(program)));
  }
  CHECK(rejects(graph.compile(ids.front()), "cyclic"));
  for (unsigned depth : {4,5}) {
    graph.reset();
    for (unsigned i = 0; i <= depth; ++i) ids[i] = *graph.image();
    for (unsigned i = 0; i < depth; ++i) {
      auto out = ids[i], input = ids[i+1];
      CHECK(graph.declare_pass({out,input})->draw(out, input, quad(program)));
    }
    auto source = ids[depth];
    CHECK(graph.declare_pass({source})->dispatch(source, job()));
    auto result = graph.compile(ids[0]);
    if (depth == 4) CHECK(result && detail::mesh_chain(*result).ordered().size() == 4);
    else CHECK(rejects(result, "mesh budget"));
  }
  for (unsigned mode = 0; mode < 3; ++mode) {
    graph.reset();
    std::array<GraphImage,2> outputs{};
    for (auto& output : outputs) {
      auto input = *graph.image();
      output = *graph.image();
      const unsigned size = mode == 0 ? 2048 : 32;
      auto compute = job(mode == 1 ? 524289 : 1, size, size);
      CHECK(graph.declare_pass({input})->dispatch(input, compute));
      CHECK(graph.declare_pass({output,input})->draw(output,input,quad(program,size,mode == 2 ? 31 : size)));
    }
    CHECK(rejects(graph.compile(outputs), mode == 2 ? "extents" : "compute budget"));
  }
  // Distinct outputs share one full-size input. Only the mesh total overflows.
  graph.reset();
  const auto input = *graph.image(), left = *graph.image(), right = *graph.image();
  CHECK(graph.declare_pass({input})->dispatch(input, job(1,2048,2048)));
  for (auto out : {left,right})
    CHECK(graph.declare_pass({out,input})->draw(out,input,quad(program,2048,2048)));
  CHECK(rejects(graph.compile(std::array{left,right}), "mesh budget"));
  graph.reset();
  const auto source = *graph.image(), dest = *graph.image();
  const auto filter = ImageFilter::create(1,1,std::array<std::uint8_t,4>{0,255,0,255}).value();
  CHECK(graph.declare_pass({source})->filter(source,filter));
  CHECK(graph.declare_pass({dest,source})->draw(dest,source,quad(program,1,1)));
  const auto pass = graph.compile(dest);
  CHECK(pass && (*pass)->filter_input == filter && detail::mesh_chain(*pass).filter == filter);
  return 0;
}
