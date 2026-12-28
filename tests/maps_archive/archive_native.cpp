// Independently generated ZIP: scripts/dev/map_fixture.py. No online fallback.
#include "../maps/xyz_probe.hpp"
#include "cgpui/maps/archive.hpp"

#include <cmath>

namespace {
using namespace cgpui;
constexpr char credit[] = "Synthetic XYZ test tiles";

unsigned inspect(const maps::MapCamera& camera, Size viewport, const RendererFramePixels& image) {
  // Sample the interior of each visible intersection away from attribution.
  const auto [origin, size] = camera.bounds();
  unsigned samples = 0;
  bool west = false, east = false;
  for (const auto& tile : camera.tiles()) {
    const auto [p, extent] = tile.bounds;
    const float x0 = std::max(p.x, origin.x), y0 = std::max(p.y, origin.y);
    const float x1 = std::min(p.x + extent.width, origin.x + size.width);
    const float y1 = std::min(p.y + extent.height, origin.y + size.height - 24);
    if (x1 - x0 < 8 || y1 - y0 < 8) continue;
    const auto pixel = image.pixel_rgba8(static_cast<unsigned>((x0 + x1) * .5 * image.width / viewport.width),
                                          static_cast<unsigned>((y0 + y1) * .5 * image.height / viewport.height));
    if (!pixel) return 0;
    const auto [z, x, y] = tile.id;
    const auto [r, g, b, a] = *pixel;
    if (a != 255 || std::abs(r - (20 + 14 * int(x))) > 2 || std::abs(g - (20 + 14 * int(y))) > 2 ||
        std::abs(b - (z == 3 ? 64 : 208)) > 2) return 0;
    west |= x + 1 == (1U << z);
    east |= x == 0;
    ++samples;
  }
  return samples >= 4 && west && east ? samples : 0;
}
} // namespace

int main(int argc, char** argv) try {
  if (argc != 3) return 2;
  lab::maps::Scene scene(std::make_shared<maps::ArchiveSource>(argv[2], credit));
  return xyz_probe::run("map.archive", argv[1], credit, scene, inspect);
} catch (const std::exception& e) {
  std::cerr << e.what() << '\n';
  return 2;
}
