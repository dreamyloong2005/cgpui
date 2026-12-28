#include "fixture.hpp"
#include "../../src/ui/ui_paint_internal.hpp"

namespace {
struct Sink final : cgpui::RenderFrame {
  cgpui::ImageDraw image;
  void clear(cgpui::Color) override {}
  void draw_rect(const cgpui::SolidRect&) override {}
  void draw_image(const cgpui::ImageDraw& value) override { image = value; }
  cgpui::Result<void> present() override { return {}; }
};
} // namespace

int main() {
  using namespace cgpui;
  using namespace lab::graph;
  GraphImage name;
  std::optional<GraphEncoder> encoder;
  std::weak_ptr<const MeshPass> producer;
  std::weak_ptr<const ComputePass> abandoned;
  PaintList list;
  {
    RenderGraph graph;
    const auto out = *graph.image(), src = *graph.image();
    auto program = RenderGraph::load_mesh(package()).value();
    auto plain = MeshProgram::load(mesh_fixture::package()).value();
    auto source = MeshPass::create(quad(plain)).value();
    producer = source;
    auto desc = quad(program);
    std::vector<float> vertices(desc.vertices.begin(), desc.vertices.end());
    std::vector<std::uint32_t> indices{0,1,2};
    std::vector<MeshRange> ranges{{0,3}};
    desc.vertices = vertices;
    desc.indices = indices;
    desc.ranges = ranges;
    CHECK(graph.declare_pass({out,src})->draw(out,src,desc));
    vertices[0] = 45;
    indices[2] = 0;
    ranges[0].index_count = 0;
    desc.params[0] = 7;
    CHECK(graph.declare_pass({src})->draw(src,source));
    auto root = graph.compile(out).value();
    CHECK(root->mesh_input == source && root->vertices[0] == -1 && root->indices[2] == 2 &&
          root->ranges[0].index_count == 3 && root->params[0] == 1);
    CHECK(list.draw_mesh({{0,0},{16,16}}, {7}, root));
    name = *graph.image();
    encoder = *graph.declare_pass({name});
    auto job_handle = job();
    abandoned = job_handle;
    CHECK(encoder->dispatch(name, job_handle));
  }
  CHECK(name.expired() && abandoned.expired() && !producer.expired());
  CHECK(rejects(encoder->dispatch(name, job()), "expired"));
  Sink sink;
  submit_paint_command_to_frame(sink, list.commands().front(), nullptr);
  list.clear();
  CHECK(sink.image.mesh && sink.image.mesh->mesh_input == producer.lock() && !sink.image.compute);
  sink.image.mesh.reset();
  CHECK(producer.expired());
  return 0;
}
