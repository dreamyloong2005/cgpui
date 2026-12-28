#include "cgpui/maps/overlay.hpp"
#include "cgpui/raster/batch.hpp"

#include <algorithm>
#include <array>
#include <iostream>
#include <limits>

#define CHECK(...) do { if (!(__VA_ARGS__)) { std::cerr << __LINE__ << ": " #__VA_ARGS__ "\n"; return 1; } } while (false)

namespace {
using namespace cgpui;
using namespace cgpui::maps;
using Pixel = std::array<std::uint8_t, 4>;
constexpr Color red{1, 0, 0}, blue{0, 0, 1}, green{0, 1, 0, 0.5F};
constexpr Pixel fill{0, 255, 0, 128};
constexpr double inf = std::numeric_limits<double>::infinity();

Pixel pixel(const raster::Batch& batch, unsigned x, unsigned y) {
  const auto& bitmap = batch.bitmap;
  const auto i = y * bitmap.stride + x * 4;
  return {bitmap.pixels.at(i), bitmap.pixels.at(i + 1), bitmap.pixels.at(i + 2), bitmap.pixels.at(i + 3)};
}

bool overlap(Rect a, Rect b) {
  return a.origin.x < b.origin.x + b.size.width && b.origin.x < a.origin.x + a.size.width &&
         a.origin.y < b.origin.y + b.size.height && b.origin.y < a.origin.y + a.size.height;
}
} // namespace

int main() {
  using enum Shape;
  OverlayLayer layer;
  MapCamera camera;
  raster::Batch batch;
  CHECK(!layer.add({0, marker, "No ID", {{0, 0}}, red}));
  CHECK(!layer.add({1, marker, "Invalid", {{inf, 0}}, red}));
  CHECK(!layer.add({1, marker, "Too many", {{0, 0}, {1, 1}}, red}));
  CHECK(!layer.add({1, line, "Collapsed", {{1, 90}, {1, 89}}, green}));
  CHECK(!layer.add({1, region, "Empty", {}, green}));
  CHECK(!layer.add({1, region, "Flat", {{1, 0}, {2, 0}, {3, 0}}, green}));
  CHECK(!layer.add({1, region, "Crossed", {{1, 0}, {4, 3}, {1, 3}, {3, 0}}, green}));

  CHECK(layer.add({1, marker, "站点", {{179, 0}}, red}));
  CHECK(!layer.add({1, line, "Duplicate", {{170, 0}, {-170, 0}}, red}));
  CHECK(layer.add({2, line, "Route", {{170, 0}, {-170, 0}}, blue}));
  CHECK(layer.add({3, region, "Bay", {{170, -10}, {-170, -10}, {-170, 10}, {170, 10}}, green}));
  layer.layout(camera);
  CHECK(layer.visible().empty() && layer.labels().empty() && !layer.pick({}));
  camera.layout({{100, 50}, {400, 240}});
  CHECK(camera.set({180, 0}, 3));
  layer.layout(camera);
  CHECK(layer.visible().size() == 3 && layer.labels().size() == 1);
  CHECK(layer.visible()[0].name == "Bay" && layer.visible()[1].shape == line);
  CHECK(layer.labels()[0].name == "站点" && layer.labels()[0].id == 1);
  CHECK(layer.pick(layer.labels()[0].bounds.origin) == 1);
  CHECK(layer.pick(camera.project({179, 0})) == 1);
  CHECK(layer.pick({270, 170}) == 2 && layer.pick({300, 195}) == 3);
  CHECK(!layer.pick({202, 170}) && !layer.pick({50, 170}));
  CHECK(batch.reset(800, 480));
  layer.draw(batch, 2);
  CHECK(pixel(batch, 388, 240) == Pixel{255, 0, 0, 255});
  CHECK(pixel(batch, 340, 240) == Pixel{0, 0, 255, 255});
  CHECK(pixel(batch, 400, 290) == fill && pixel(batch, 204, 240) == Pixel{});

  // The same short path must not take the long way through Greenwich.
  CHECK(camera.set({0, 0}, 3));
  layer.layout(camera);
  CHECK(layer.visible().empty() && !layer.pick({300, 170}) && layer.labels().empty());
  CHECK(camera.set({0, 0}, 0));
  camera.layout({{}, {640, 200}});
  layer.layout(camera);
  CHECK(layer.visible().size() == 6 && layer.labels().size() == 2);
  CHECK(layer.pick({192, 100}) == 1 && layer.pick({448, 100}) == 1 && !layer.pick({320, 100}));
  layer.clear();
  CHECK(layer.visible().empty() && layer.labels().empty() && !layer.pick({192, 100}));

  camera.layout({{}, {200, 200}});
  CHECK(camera.set({0, 0}, 2));
  Feature notch{9, region, "Notch", {}, green};
  for (Point p : std::array<Point, 7>{{{20, 20}, {180, 20}, {180, 70}, {70, 70},
                                       {70, 180}, {20, 180}, {20, 20}}})
    notch.points.push_back(camera.unproject(p));
  for (int winding = 0; winding < 2; ++winding) {
    CHECK(layer.add(notch));
    layer.layout(camera);
    CHECK(layer.pick({40, 130}) == 9 && layer.pick({105, 45}) == 9 && !layer.pick({110, 120}));
    CHECK(batch.reset(200, 200));
    layer.draw(batch, 1);
    CHECK(pixel(batch, 40, 130) == fill && pixel(batch, 105, 45) == fill && pixel(batch, 110, 120) == Pixel{});
    std::ranges::reverse(notch.points);
    layer.clear();
  }
  CHECK(layer.add({1, line, "Offscreen", {camera.unproject({-120, 90}), camera.unproject({90, -120})}, red}));
  CHECK(layer.add({2, region, "Enclosing", {{-50, 50}, {50, 50}, {50, -50}, {-50, -50}}, green}));
  layer.layout(camera);
  CHECK(layer.visible().size() == 1 && layer.pick({1, 1}) == 2);
  layer.clear();

  // Hidden labels must not remove markers from accessibility or picking.
  for (std::uint64_t i = 1; i <= 10; ++i) CHECK(layer.add({i, marker, "Port", {{0, 0}}, red}));
  layer.layout(camera);
  CHECK(layer.visible().size() == 10 && !layer.labels().empty() && layer.labels().size() < 10);
  CHECK(layer.pick({100, 100}) == 10);
  for (const auto& label : layer.labels()) {
    CHECK(contains(camera.bounds(), label.bounds.origin) && layer.pick(label.bounds.origin) == label.id);
    for (const auto& item : layer.visible()) CHECK(!overlap(label.bounds, item.bounds));
    for (const auto& other : layer.labels())
      if (label.id != other.id) CHECK(!overlap(label.bounds, other.bounds));
  }
  camera.layout({});
  layer.layout(camera);
  CHECK(layer.visible().empty() && layer.labels().empty());
  return 0;
}
