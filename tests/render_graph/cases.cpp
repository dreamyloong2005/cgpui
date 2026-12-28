#include "cases.hpp"
#include "geometry.hpp"

#include <array>
#include <iostream>

namespace lab::graph {
namespace {
using namespace cgpui;

ComputePass::Handle bars(const ComputeProgram::Handle& program, bool mirror) {
  // Only the first lane of the second 128-thread group paints the shortest bar.
  std::array<std::uint32_t, 129> input{};
  constexpr unsigned counts[]{32, 28, 24, 18, 14, 8, 4, 1};
  unsigned next = 0;
  for (unsigned i = 0; i < 8; ++i)
    for (unsigned n = 0; n < counts[i]; ++n) input[next++] = mirror ? 7 - i : i;
  return ComputePass::create({32, 32, program, input, 8, {32}}).value_or(nullptr);
}

ImageFilter::Handle pattern() {
  std::array<std::uint8_t, 32 * 32 * 4> rgba{};
  for (unsigned y = 0; y < 32; ++y) {
    for (unsigned x = 0; x < 32; ++x) {
      const auto i = (y * 32 + x) * 4;
      if (x < 7) rgba[i] = 224;
      if (x == 13 && y == 10) rgba[i + 1] = 192;
      if (y >= 19) rgba[i + 2] = 160;
      rgba[i + 3] = 255;
    }
  }
  return ImageFilter::create(32, 32, rgba, .25F, .25F).value_or(nullptr);
}
} // namespace

Row record(const Programs& programs, bool mixed) {
  using namespace cgpui;
  RenderGraph graph;
  auto first = graph.image(), second = graph.image(), source = graph.image();
  if (!first || !second || !source) return {};
  auto sample = [&](GraphImage output, GraphImage input, const MeshProgram::Handle& program, float green) {
    auto desc = quad(program);
    desc.params[1] = green;
    auto encoder = graph.declare_pass({output, input});
    return encoder && encoder->draw(output, input, desc);
  };
  // Record consumers first. Exports intentionally include the intermediate
  // images, in a different order from both recording and execution.
  std::array<Tile, 4> tiles;
  std::array<GraphImage, 4> outputs;
  if (!sample(*second, *first, programs.swap, .5F)) return {};
  if (mixed) {
    auto plain = graph.image(), tinted = graph.image();
    if (!plain || !tinted || !sample(*tinted, *plain, programs.swap, 1)) return {};
    auto desc = quad(programs.tint);
    desc.params = {0, 0, 0, 0, .75F, .25F, .5F, 1};
    auto encoder = graph.declare_pass({*plain});
    if (!encoder || !encoder->draw(*plain, MeshPass::create(desc).value_or(nullptr))) return {};
    outputs = {*tinted, *second, *plain, *first};
    tiles = {Tile::tinted, Tile::second, Tile::plain, Tile::first};
  } else {
    auto fork = graph.image(), filtered = graph.image(), image = graph.image();
    if (!fork || !filtered || !image || !sample(*fork, *first, programs.copy, .25F) ||
        !sample(*filtered, *image, programs.swap, 1)) return {};
    auto encoder = graph.declare_pass({*image});
    if (!encoder || !encoder->filter(*image, pattern())) return {};
    outputs = {*second, *fork, *first, *filtered};
    tiles = {Tile::second, Tile::fork, Tile::first, Tile::filtered};
  }
  if (!sample(*first, *source, programs.copy, .5F)) return {};
  auto encoder = graph.declare_pass({*source});
  if (!encoder || !encoder->dispatch(*source, bars(programs.bars, mixed))) return {};
  auto result = graph.compile(outputs);
  if (!result) {
    std::cerr << "S5 compile: " << result.error().message << '\n';
    return {};
  }
  Row row;
  for (unsigned i = 0; i < row.size(); ++i) row[i] = {tiles[i], (*result)[i]};
  return row;
}

} // namespace lab::graph
