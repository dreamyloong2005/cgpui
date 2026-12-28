// Pixel expectations are independent of both the MVT decoder and survey().
#include "../maps/xyz_probe.hpp"
#include "../../examples/maps_vector/survey.hpp"

#include <cmath>

namespace {
using namespace cgpui;
constexpr char credit[] = "Synthetic MVT survey";

struct SurveyPixels {
  bool night;

  unsigned operator()(const maps::MapCamera& camera, Size viewport, const RendererFramePixels& image) const {
    const auto [origin, size] = camera.bounds();
    unsigned samples = 0;
    bool west = false, east = false;
    for (const auto& tile : camera.tiles()) {
      const auto [p, extent] = tile.bounds;
      if (p.x < origin.x || p.y < origin.y || p.x + extent.width > origin.x + size.width ||
          p.y + extent.height > origin.y + size.height - 24) continue;
      const auto [z, x, y] = tile.id;
      const auto at = [&](float u, float v, unsigned rgb) {
        const auto pixel = image.pixel_rgba8(static_cast<unsigned>((p.x + u) * image.width / viewport.width),
                                            static_cast<unsigned>((p.y + v) * image.height / viewport.height));
        if (!pixel) return false;
        const auto [r, g, b, a] = *pixel;
        if (a != 255 || std::abs(r - int(rgb >> 16)) > 2 || std::abs(g - int(rgb >> 8 & 255)) > 2 ||
            std::abs(b - int(rgb & 255)) > 2) {
          std::cerr << "xyz=" << z << '/' << x << '/' << y << " local=" << u << ',' << v
                    << " actual=" << +r << ',' << +g << ',' << +b << ',' << +a << '\n';
          return false;
        }
        ++samples;
        return true;
      };
      const unsigned bg = night ? 0x0b1b32 : 0xc7e6fa, port = night ? 0x4decf1 : 0x00659a;
      const unsigned land = x < (1u << (z - 1)) ? (night ? 0x1c5555 : 0x88caaa) : (night ? 0x524840 : 0xefd5a1);
      const unsigned route = z == 3 ? (night ? 0xc7995c : 0xca6324) : (night ? 0xeec6ff : 0x8342a0);
      if (!at(8, 8, bg) || !at(88, 88, bg) || !at(40, 40, land) || !at(48, 160, route) ||
          !at(48, 164.5f, night ? 0x050e1c : 0xffffff) || !at(128, 160, port) ||
          !at(192, 64, port) || !at(2, 160, route) || !at(254, 160, route)) return 0;
      west |= x + 1 == (1U << z);
      east |= x == 0;
    }
    return west && east ? samples : 0;
  }
};
} // namespace

int main(int argc, char** argv) try {
  if (argc != 3 && !(argc == 4 && std::string_view(argv[3]) == "--night")) return 2;
  const bool night = argc == 4;
  lab::maps::Scene scene(std::make_shared<maps::VectorSource>(argv[2], credit, lab::maps::survey(night)));
  return xyz_probe::run("map.vector", argv[1], credit, scene, SurveyPixels{night});
} catch (const std::exception& e) {
  std::cerr << e.what() << '\n';
  return 2;
}
