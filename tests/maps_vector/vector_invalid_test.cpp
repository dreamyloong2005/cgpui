#include "fixture.hpp"

#include <limits>
#include <string>

namespace {
using namespace cgpui::maps;
using namespace mvt_fixture;
constexpr TileId id{0, 0, 0};

// Validation must include unstyled layers and features.
bool valid(const Bytes& bytes, const VectorStyle& style = {}) {
  return render_vector_tile(id, bytes, style).has_value();
}

Bytes tagged(const Bytes& tags, const Bytes& value) {
  Bytes data = message(2, feature(1, {9, 4, 4}, tags));
  text(data, 3, "key");
  field(data, 4, value);
  Bytes tile;
  layer(tile, "properties", data);
  return tile;
}

Bytes points(unsigned count) {
  auto geometry = words({(count << 3) | 1});
  for (unsigned i = 0; i < count; ++i) {
    geometry.push_back(i % 2 ? 1 : 2);
    geometry.push_back(0);
  }
  return feature(1, geometry);
}

Bytes repeated(unsigned count, const Bytes& item) {
  Bytes features;
  for (unsigned i = 0; i < count; ++i) field(features, 2, item);
  Bytes tile;
  layer(tile, "repeated", features);
  return tile;
}
} // namespace

int main() {
  CHECK(valid({}));
  CHECK(!valid({0, 0}) && !valid({26, 2, 0}) && !valid({26, 0x80}));
  CHECK(!valid({0x0d, 0, 1, 2}) && !valid({0x09, 0, 1, 2, 3, 4, 5, 6}));
  CHECK(!valid({0x0b, 0x0c}) && !valid({0x1f})); // group and unknown wire type
  CHECK(!valid({0x18, 1})); // layers must use length-delimited encoding
  Bytes overflow{8};
  overflow.insert(overflow.end(), 9, 0xff);
  overflow.push_back(2);
  CHECK(!valid(overflow)); // >64 bits
  Bytes length{26};
  varint(length, 1ULL << 32);
  CHECK(!valid(length));
  Bytes oversized = words({9, 4});
  varint(oversized, 1ULL << 32);
  CHECK(!valid(single(feature(1, oversized))));

  CHECK(!valid(message(3, {40, 1, 120, 2}))); // no name
  CHECK(!valid(message(3, {10, 1, 'x', 40, 1}))); // no version
  CHECK(!valid(message(3, {10, 1, 'x', 120, 2}))); // no extent
  for (auto extent : {0u, 1u, 65536u, 65537u}) {
    Bytes tile;
    layer(tile, "layer", {}, extent);
    CHECK(valid(tile) == (extent != 0 && extent <= 65536));
  }
  Bytes old;
  layer(old, "layer", {}, 256, 1);
  CHECK(!valid(old));
  Bytes duplicate;
  layer(duplicate, "layer", {});
  layer(duplicate, "layer", {});
  CHECK(!valid(duplicate));
  Bytes bad_utf8;
  layer(bad_utf8, "\xc0\x80", {});
  CHECK(!valid(bad_utf8));
  Bytes many_layers;
  for (int i = 0; i < 64; ++i) layer(many_layers, std::to_string(i), {});
  CHECK(valid(many_layers));
  layer(many_layers, "overflow", {});
  CHECK(!valid(many_layers));

  const auto name = message(1, {'X'});
  CHECK(valid(tagged({0, 0}, name)));
  CHECK(!valid(tagged({0}, name)) && !valid(tagged({0, 0, 0, 0}, name)));
  CHECK(!valid(tagged({1, 0}, name)) && !valid(tagged({0, 1}, name)));
  CHECK(!valid(tagged({0, 0}, {})) && !valid(tagged({0, 0}, {56, 2})));
  CHECK(!valid(tagged({0, 0}, {56, 1, 40, 1}))); // two property alternatives
  CHECK(!valid(tagged({0, 0}, {10, 1, 0xff})));
  CHECK(!valid(single({24, 1})) && !valid(single(message(4, {9, 1, 1}))));
  CHECK(!valid(single(feature(0, {9, 1, 1}))) && !valid(single(feature(4, {9, 1, 1}))));

  for (const auto& geometry : {Bytes{1}, Bytes{10, 2, 2}, Bytes{9, 0x80}, Bytes{9, 1},
                               Bytes{9, 2, 2, 15}, words({0xfffffff9u, 0, 0}),
                               words({9, 1026, 0}), words({9, 0, 513})})
    CHECK(!valid(single(feature(1, geometry))));
  CHECK(valid(single(feature(1, words({9, 1024, 511}))))); // +2 extents, -1 extent
  CHECK(!valid(single(feature(2, {9, 0, 0}))));
  CHECK(!valid(single(feature(2, {9, 0, 0, 10, 0, 0})))); // zero-length segment
  CHECK(!valid(single(feature(2, {9, 0, 0, 10, 2, 2, 15}))));
  const Bytes triangle{9, 0, 0, 18, 8, 0, 0, 8, 15};
  CHECK(valid(single(feature(3, triangle))));
  for (const Bytes& ring : {Bytes{9, 0, 0, 18, 8, 0, 0, 8}, // missing ClosePath
                            Bytes{9, 0, 0, 18, 0, 8, 8, 0, 15}, // hole first
                            Bytes{9, 0, 0, 18, 8, 0, 8, 0, 15}, // zero area
                            Bytes{9, 0, 0, 26, 8, 0, 0, 8, 7, 7, 15}}) // redundant last vertex
    CHECK(!valid(single(feature(3, ring))));

  CHECK(valid(single(points(4096))) && !valid(single(points(4097))));
  CHECK(valid(repeated(8, points(4096))) && !valid(repeated(9, points(4096))));
  CHECK(valid(repeated(4096, points(1))) && !valid(repeated(4097, points(1))));
  // Repeating matching rules must still respect the draw budget.
  VectorStyle passes;
  passes.rules.resize(3, {"*", Shape::marker, {1, 0, 0}, 1});
  CHECK(!valid(repeated(4096, points(1)), passes));
  CHECK(!valid(repeated(8, points(4096)), passes));

  // Few vertices can still imply millions of pixels of overdraw. Hidden
  // passes do not spend the raster budget and the same small marks fit.
  const auto many = single(points(1024));
  CHECK(valid(many, passes));
  VectorStyle large{{}, {{"*", Shape::marker, {1, 0, 0}, 64}}};
  CHECK(!valid(many, large));
  large.rules[0].min_zoom = 1;
  CHECK(valid(many, large));
  large.rules[0].min_zoom = 0;
  large.rules[0].color.a = 0;
  CHECK(valid(many, large));
  const auto roads = repeated(512, feature(2, words({9, 0, 0, 10, 512, 512})));
  CHECK(valid(roads, {{}, {{"*", Shape::line, {0, 1, 0}, 2}}}));
  CHECK(!valid(roads, {{}, {{"*", Shape::line, {0, 1, 0}, 64}}}));
  const auto squares = repeated(128, feature(3, words({9, 0, 0, 26, 512, 0, 0, 512, 511, 0, 15})));
  CHECK(valid(squares));
  CHECK(!valid(squares, {{}, {{"*", Shape::region, {0, 0, 1}}}}));

  const auto nan = std::numeric_limits<float>::quiet_NaN();
  const auto style_ok = [&](VectorRule rule) { return valid({}, {{}, {rule}}); };
  CHECK(style_ok({"*", Shape::marker, {}, 64, 20, 20}));
  CHECK(!style_ok({"", Shape::line}) && !style_ok({"\xff", Shape::marker}));
  CHECK(!style_ok({"*", Shape::line, {}, 1, 5, 4}) && !style_ok({"*", Shape::line, {}, 1, 0, 21}));
  CHECK(!style_ok({"*", static_cast<Shape>(-1)}) && !style_ok({"*", Shape::line, {0, 2, 0}}));
  CHECK(!style_ok({"*", Shape::line, {}, 1, 0, 20, "", "orphan"}));
  CHECK(!valid({}, {{nan, 0, 0}, {}}));
  for (const float size : {0.F, -1.F, 65.F, nan}) CHECK(!style_ok({"*", Shape::marker, {}, size}));
  passes.rules.resize(64, passes.rules.front());
  CHECK(valid({}, passes));
  passes.rules.push_back(passes.rules.front());
  CHECK(!valid({}, passes));
  return 0;
}
