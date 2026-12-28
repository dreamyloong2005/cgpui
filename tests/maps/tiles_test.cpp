#include "cgpui/maps/tiles.hpp"
#include "../../examples/maps_scene/offline.hpp"

#include <array>
#include <chrono>
#include <cmath>
#include <cstdint>
#include <fstream>
#include <iostream>
#include <limits>
#include <span>
#include <stdexcept>

#define CHECK(x) do { if (!(x)) { std::cerr << __LINE__ << ": " #x "\n"; return 1; } } while (false)

namespace {
namespace fs = std::filesystem;
using namespace cgpui;
using namespace cgpui::maps;

// Generated monochrome image, not a map asset: 256 identical scanlines,
// filter 0 followed by 16 white bytes and 16 black bytes, compressed by zlib.
constexpr std::uint8_t png[]{
    0x89, 0x50, 0x4e, 0x47, 0x0d, 0x0a, 0x1a, 0x0a, 0x00, 0x00, 0x00, 0x0d, 0x49, 0x48,
    0x44, 0x52, 0x00, 0x00, 0x01, 0x00, 0x00, 0x00, 0x01, 0x00, 0x01, 0x00, 0x00, 0x00,
    0x00, 0x74, 0x09, 0x95, 0xcb, 0x00, 0x00, 0x00, 0x34, 0x49, 0x44, 0x41, 0x54, 0x78,
    0xda, 0xed, 0xca, 0xa1, 0x01, 0x00, 0x00, 0x0c, 0x02, 0x20, 0xff, 0x7f, 0x7a, 0xeb,
    0x5e, 0x60, 0x80, 0x4c, 0xae, 0xa4, 0x09, 0x82, 0x20, 0x08, 0x82, 0x20, 0x08, 0x82,
    0x20, 0x08, 0x82, 0x20, 0x08, 0x82, 0x20, 0x08, 0x82, 0x20, 0x08, 0x82, 0x20, 0x08,
    0x82, 0x20, 0x6c, 0x87, 0x07, 0x11, 0xe9, 0xf0, 0xe2, 0xef, 0xe3, 0x22, 0x8a, 0x00,
    0x00, 0x00, 0x00, 0x49, 0x45, 0x4e, 0x44, 0xae, 0x42, 0x60, 0x82};

struct Fixture {
  fs::path root;
  fs::path file = root / "2" / "3" / "1.png";
  ~Fixture() {
    std::error_code ec;
    fs::remove(file, ec);
    fs::remove(file.parent_path(), ec);
    fs::remove(root / "2", ec);
    fs::remove(root, ec);
  }
  bool save(std::span<const std::uint8_t> bytes) const {
    std::ofstream out(file, std::ios::binary | std::ios::trunc);
    out.write(reinterpret_cast<const char*>(bytes.data()), static_cast<std::streamsize>(bytes.size()));
    out.close();
    return out.good();
  }
};

bool valid(const DecodedImageBitmap& tile) {
  return tile.format == ImageFormat::rgba8_unorm && tile.width == 256 && tile.height == 256 &&
         tile.stride == 1024 && tile.pixels.size() == 256 * 1024;
}
} // namespace

int main() {
  const auto root = fs::temp_directory_path() /
      ("cgpui-tiles-" + std::to_string(std::chrono::steady_clock::now().time_since_epoch().count()));
  CHECK(fs::create_directory(root));
  const Fixture fixture{root};
  CHECK(fs::create_directories(fixture.file.parent_path()));
  try {
    DirectorySource invalid(root, "");
    return 1;
  } catch (const std::invalid_argument&) {}
  const DirectorySource files(root, "Test fixture");
  const lab::maps::Offline islands;
  const TileId id{2, 3, 1};
  CHECK(files.attribution() == "Test fixture" && islands.attribution().contains("Fictional"));
  CHECK(!files.load(id, {}));
  CHECK(fixture.save(png));
  const auto decoded = files.load(id, {});
  CHECK(decoded && valid(*decoded));
  for (unsigned y : {0U, 255U}) {
    const auto row = y * 1024;
    CHECK(decoded->pixels[row + 127 * 4] == 255 && !decoded->pixels[row + 128 * 4]);
    CHECK(decoded->pixels[row + 1023] == 255);
  }
  CHECK(!files.load({2, 1, 3}, {}));
  std::stop_source cancelled;
  cancelled.request_stop();
  for (const TileSource* source : std::array<const TileSource*, 2>{&files, &islands}) {
    CHECK(!source->load(id, cancelled.get_token()));
    CHECK(!source->load({std::numeric_limits<unsigned>::max(), 0, 0}, {}));
    CHECK(!source->load({0, 1, 0}, {}) && !source->load({20, 0, 1U << 20}, {}));
  }
  fs::resize_file(fixture.file, 1024 * 1024 + 1);
  CHECK(!files.load(id, {}));
  CHECK(fixture.save(std::span(png).first(33)) && !files.load(id, {}));
  auto bad = std::to_array(png);
  bad[16] = 0x7f;
  CHECK(fixture.save(bad) && !files.load(id, {}));
  bad[0] = 0;
  CHECK(fixture.save(bad) && !files.load(id, {}));
  fs::resize_file(fixture.file, 0);
  CHECK(!files.load(id, {}));

  const auto west = islands.load({3, 7, 3}, {});
  const auto east = islands.load({3, 0, 3}, {});
  CHECK(west && east && valid(*west) && valid(*east));
  const auto repeated = islands.load({3, 7, 3}, {});
  CHECK(repeated && repeated->pixels == west->pixels);
  // The date-line strait is ocean on both sides and must not have a tile seam.
  const auto offset = 199 * 1024;
  for (int c = 0; c < 4; ++c)
    CHECK(std::abs(west->pixels[offset + 1020 + c] - east->pixels[offset + c]) <= 4);
  CHECK(east->pixels[offset + 2] > east->pixels[offset + 1]);
  const auto hill = 141 * 1024 + 162 * 4;
  CHECK(east->pixels[hill + 1] > east->pixels[hill + 2]);
  for (auto address : {TileId{0, 0, 0}, TileId{20, (1U << 20) - 1, 500'000}}) {
    const auto tile = islands.load(address, {});
    CHECK(tile && valid(*tile));
    for (std::size_t i = 3; i < tile->pixels.size(); i += 4) CHECK(tile->pixels[i] == 255);
  }
  return 0;
}
