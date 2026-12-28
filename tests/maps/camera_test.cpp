#include "cgpui/maps/camera.hpp"

#include <algorithm>
#include <cmath>
#include <iostream>
#include <limits>
#include <random>

#define CHECK(...) do { if (!(__VA_ARGS__)) { std::cerr << __LINE__ << ": " #__VA_ARGS__ "\n"; return 1; } } while (false)

namespace {
using namespace cgpui;
using namespace cgpui::maps;

bool close_point(Point a, Point b) {
  return std::abs(a.x - b.x) < 0.001F && std::abs(a.y - b.y) < 0.001F;
}

bool close_geo(Geo a, Geo b) {
  return std::abs(std::remainder(a.lon - b.lon, 360.0)) < 1e-9 && std::abs(a.lat - b.lat) < 1e-9;
}
} // namespace

int main() {
  static_assert(TileId{0, 0, 0}.valid() && !TileId{0, 1, 0}.valid());
  static_assert(TileId{20, 1'048'575, 1'048'575}.valid() && !TileId{20, 0, 1'048'576}.valid());
  static_assert(!TileId{std::numeric_limits<unsigned>::max(), 0, 0}.valid());
  MapCamera camera;
  CHECK(camera.tiles().empty() && !camera.drag({1, 1}) && !camera.zoom_at(1, {}));
  CHECK(camera.center() == Geo{} && camera.world_width() == 256);
  camera.layout({{20, 40}, {256, 256}});
  constexpr Point center{148, 168};
  CHECK(close_point(camera.project({0, 0}), center));
  CHECK(close_point(camera.project({90, 66.51326044311186}), {212, 104}));
  CHECK(close_geo(camera.unproject({20, 40}), {-180, 85.0511287798066}));
  CHECK(close_geo(camera.unproject({276, 296}), {-180, -85.0511287798066}));
  auto tiles = camera.tiles();
  CHECK(tiles.size() == 1 && tiles[0].visible && tiles[0].id == TileId{0, 0, 0});
  CHECK(tiles[0].bounds.size.width == 256 && close_point(tiles[0].bounds.origin, {20, 40}));

  camera.layout({{0, 0}, {768, 512}});
  tiles = camera.tiles();
  CHECK(tiles.size() == 3);
  for (unsigned i = 0; i < tiles.size(); ++i) {
    CHECK(tiles[i].id == TileId{0, 0, 0} && tiles[i].visible);
    CHECK(close_point(tiles[i].bounds.origin, {i * 256.0F, 128}));
  }
  CHECK(!camera.drag({256, 0}));
  CHECK(camera.set({540, 90}, -1) && camera.zoom() == 0);
  CHECK(close_geo(camera.center(), {-180, 85.0511287798066}));
  CHECK(!camera.drag({0, 100}) && !camera.zoom_at(-1, center));
  CHECK(camera.set({0, -90}, 80) && camera.zoom() == 20);
  CHECK(close_geo(camera.center(), {0, -85.0511287798066}) && !camera.drag({0, -20}));
  CHECK(camera.world_width() == 268435456);
  for (auto tile : camera.tiles()) CHECK(tile.id.y < (1U << 20));

  camera.layout({{20, 40}, {256, 256}});
  CHECK(camera.set({179, 0}, 2));
  tiles = camera.tiles();
  CHECK(tiles.size() == 4 && tiles[0].id == TileId{2, 3, 1} && tiles[1].id == TileId{2, 0, 1});
  CHECK(close_point(camera.project({-179, 0}), {148 + 1024.0F / 180, 168}));
  CHECK(camera.drag({-12, 0}) && camera.center().lon < -175);
  CHECK(close_point(camera.project({179, 0}), {136, 168}));
  CHECK(camera.set({0, 0}, 2.5));
  tiles = camera.tiles(1);
  CHECK(tiles.size() == 16 && std::ranges::count(tiles, true, &TilePlacement::visible) == 4);
  CHECK(camera.tiles().size() == 4);
  for (const auto& tile : tiles) {
    CHECK(tile.id.z == 2 && tile.id.x < 4 && tile.id.y < 4);
    CHECK(std::abs(tile.bounds.size.width - 256 * std::sqrt(2.0)) < 0.001);
  }

  camera.layout({{40, 90}, {960, 480}});
  std::mt19937 rng(0xC7);
  std::uniform_real_distribution<double> longitude(-180, 180), latitude(-60, 60), zoom(4, 19);
  for (int i = 0; i < 3000; ++i) {
    const Geo geo{longitude(rng), latitude(rng)};
    CHECK(camera.set(geo, zoom(rng)) && close_geo(camera.center(), geo));
    const Point point{40.0F + rng() % 960, 90.0F + rng() % 480};
    const auto picked = camera.unproject(point);
    CHECK(close_point(camera.project(picked), point));
    CHECK(camera.zoom_at(0.75, point) && close_geo(camera.unproject(point), picked));
    CHECK(close_point(camera.project(picked), point));
    CHECK(camera.drag({37.25F, -19.5F}));
    CHECK(close_point(camera.project(picked), {point.x + 37.25F, point.y - 19.5F}));
    CHECK(camera.drag({-37.25F, 19.5F}) && camera.zoom_at(-0.75, point));
    CHECK(close_geo(camera.center(), geo));
  }

  const auto before = camera.center();
  const auto level = camera.zoom();
  const auto nan = std::numeric_limits<double>::quiet_NaN();
  const auto inf = std::numeric_limits<float>::infinity();
  const auto huge = std::numeric_limits<float>::max();
  CHECK(!camera.set({nan, 0}, 2) && !camera.set({0, inf}, 2) && !camera.set({}, nan));
  CHECK(!camera.drag({inf, 0}) && !camera.zoom_at(nan, {}) && !camera.zoom_at(1, {0, inf}));
  CHECK(camera.zoom() == level && camera.center() == before);
  for (auto bad : {Rect{}, Rect{{inf, 0}, {10, 10}}, Rect{{0, huge}, {40, 40}},
                   Rect{{}, {-1, 40}}, Rect{{}, {100, inf}}, Rect{{}, {huge, huge}}}) {
    camera.layout(bad);
    CHECK(!camera.bounds().size.width && camera.tiles(1000).empty());
  }
  CHECK(camera.center() == before && camera.zoom() == level);
  camera.layout({{-200, -300}, {12'288, 12'288}});
  CHECK(camera.set({1, 1}, 12));
  const auto full = camera.tiles(std::numeric_limits<unsigned>::max());
  CHECK(!full.empty() && full.size() <= 57 * 57 && full.size() == camera.tiles(4).size());
  return 0;
}
