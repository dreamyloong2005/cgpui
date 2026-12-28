#include "fixture.hpp"

#include <stop_token>

namespace {
using namespace cgpui::maps;
using namespace mvt_fixture;
constexpr TileId id{3, 7, 2};

Bytes survey() {
  Bytes tile;
  // Three markers at (180,176), (120,128), (96,96), encoded at extent 512.
  Bytes points;
  field(points, 2, feature(1, words({25, 720, 704, 239, 191, 95, 127}), {0, 0, 1, 1}));
  text(points, 3, "kind");
  text(points, 3, "code");
  Bytes value;
  text(value, 1, "港");
  field(points, 4, value);
  field(points, 4, words({5 * 8, 7})); // uint_value: 7
  layer(tile, "ports", points, 512);

  // Two disjoint paths, extending 8 px past both tile edges. The second
  // MoveTo is relative to the end of the first path, not the origin.
  const auto lines = words({9, 15, 192, 10, 544, 0, 9, 0, 64, 10, 543, 0});
  layer(tile, "paths", message(2, feature(2, lines)));

  // Positive outer ring, negative hole, second outer ring in Y-down
  // coordinates. ClosePath does not move the MVT delta cursor.
  const auto rings = words({9, 24, 24, 26, 208, 0, 0, 208, 207, 0, 15,
                            9, 40, 167, 26, 0, 80, 80, 0, 0, 79, 15,
                            9, 176, 256, 26, 128, 0, 0, 128, 127, 0, 15});
  layer(tile, "land", message(2, feature(3, rings)));
  return tile;
}
} // namespace

int main() {
  const auto bytes = survey();
  // Rule order deliberately reverses source layer order.
  VectorStyle style{{0, 0, 0}, {
      {"land", Shape::region, {0, 1, 0}},
      {"*", Shape::line, {0, 0, 1}, 8},
      {"ports", Shape::marker, {1, 0, 0}, 8, 3, 4, "kind", "港"},
      {"other", Shape::marker, {1, 1, 1}, 14},
      {"ports", Shape::marker, {1, 1, 1}, 14, 0, 20, "kind", "other"},
      {"ports", Shape::marker, {1, 1, 1}, 14, 0, 20, "missing", "港"},
      {"ports", Shape::marker, {1, 1, 1}, 14, 0, 20, "code", "7"}}};
  const auto image = render_vector_tile(id, bytes, style);
  CHECK(image);
  CHECK(pixel(*image, 20, 20, {0, 255, 0, 255}));
  CHECK(pixel(*image, 50, 50, {0, 0, 0, 255})); // hole
  CHECK(pixel(*image, 134, 140, {0, 0, 0, 255})); // between polygons
  CHECK(pixel(*image, 192, 200, {0, 255, 0, 255}));
  for (auto y : {96u, 128u}) {
    for (auto x : {0u, 32u, 255u}) CHECK(pixel(*image, x, y, {0, 0, 255, 255}));
  }
  CHECK(pixel(*image, 32, 99, {0, 0, 255, 255}));
  CHECK(pixel(*image, 32, 101, {0, 255, 0, 255}));
  CHECK(pixel(*image, 180, 176, {255, 0, 0, 255}));
  CHECK(pixel(*image, 120, 128, {255, 0, 0, 255}));
  CHECK(pixel(*image, 96, 96, {255, 0, 0, 255}));
  CHECK(pixel(*image, 102, 96, {255, 0, 0, 255}));
  CHECK(pixel(*image, 105, 96, {0, 0, 255, 255}));
  for (auto z : {2u, 4u, 5u}) {
    const auto zoomed = render_vector_tile({z, 1, 0}, bytes, style);
    CHECK(zoomed && pixel(*zoomed, 96, 96, {z == 4 ? 255 : 0, 0, z == 4 ? 0 : 255, 255}));
  }

  // Packed geometry split across fields plus unpacked y. Unknown fields
  // use all four common wire types and must not shift the command cursor.
  Bytes point = words({24, 1, 34, 1, 9, 34, 1, 80, 32, 80});
  auto tile = single(point);
  const Bytes unknown{0x08, 1, 0x11, 0, 0, 0, 0, 0, 0, 0, 0, 0x22, 1, 42, 0x2d, 0, 0, 0, 0};
  tile.insert(tile.end(), unknown.begin(), unknown.end());
  VectorStyle alpha{{0, 0, 0, 0}, {{"spots", Shape::marker, {1, 0, 0, .5F}, 6}}};
  const auto translucent = render_vector_tile(id, tile, alpha);
  CHECK(translucent && pixel(*translucent, 40, 40, {255, 0, 0, 128}, 1)); // straight, not premultiplied
  CHECK(pixel(*translucent, 10, 40, {0, 0, 0, 0}));
  alpha.background = {0, 0, 1};
  const auto over = render_vector_tile(id, tile, alpha);
  CHECK(over && pixel(*over, 40, 40, {128, 0, 127, 255}, 1));
  const auto empty = render_vector_tile(id, {}, alpha);
  CHECK(empty && pixel(*empty, 40, 40, {0, 0, 255, 255}));
  std::stop_source cancelled;
  cancelled.request_stop();
  CHECK(!render_vector_tile(id, bytes, style, cancelled.get_token()));
  CHECK(!render_vector_tile(id, {}, style, cancelled.get_token()));
  return 0;
}
