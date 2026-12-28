#include "fixture.hpp"

#include <chrono>
#include <filesystem>
#include <fstream>
#include <future>
#include <limits>
#include <stdexcept>
#include <stop_token>
#include <string>

namespace {
namespace fs = std::filesystem;
using namespace cgpui::maps;
using namespace mvt_fixture;
constexpr TileId first{3, 7, 1}, second{3, 1, 7};
constexpr std::string_view credit = "Local vector survey";

struct Fixture {
  fs::path root;
  fs::path a = root / "3" / "7" / "1.mvt";
  fs::path b = root / "3" / "1" / "7.mvt";
  ~Fixture() {
    std::error_code ec;
    for (const auto& path : {a, b, a.parent_path(), b.parent_path(), root / "3", root})
      fs::remove(path, ec);
  }
};

bool write_file(const fs::path& path, const Bytes& data) {
  std::ofstream file(path, std::ios::binary | std::ios::trunc);
  if (!data.empty())
    file.write(reinterpret_cast<const char*>(data.data()), static_cast<std::streamsize>(data.size()));
  file.close();
  return file.good();
}

bool rejected(const fs::path& root, std::string_view label, const VectorStyle& style) {
  try {
    VectorSource invalid(root, std::string(label), style);
    return false;
  } catch (const std::invalid_argument&) { return true; }
}
} // namespace

int main() {
  const auto root = fs::temp_directory_path() /
      ("cgpui-vector-" + std::to_string(std::chrono::steady_clock::now().time_since_epoch().count()));
  CHECK(fs::create_directory(root));
  const Fixture files{root};
  CHECK(fs::create_directories(files.a.parent_path()) && fs::create_directories(files.b.parent_path()));
  VectorStyle style{{0, 0, 1}, {{"spots", Shape::marker, {1, 0, 0}, 6}}};
  CHECK(rejected({}, credit, style) && rejected(root, "", style) && rejected(root, " \t ", style));
  auto invalid = style;
  invalid.rules[0].size = 0;
  CHECK(rejected(root, credit, invalid));

  const auto left = single(feature(1, words({9, 40, 64})));
  const auto right = single(feature(1, words({9, 460, 64})));
  CHECK(write_file(files.a, left) && write_file(files.b, right));
  {
    const VectorSource source(root, std::string(credit), style);
    CHECK(source.attribution() == credit);
    style.rules[0].color = {0, 1, 0}; // source owns its style
    CHECK(!source.load({3, 1, 1}, {}));
    for (auto id : {TileId{0, 0, 1}, TileId{20, 1U << 20, 0}, TileId{21, 0, 0},
                    TileId{std::numeric_limits<unsigned>::max(), 0, 0}})
      CHECK(!source.load(id, {}) && !render_vector_tile(id, left, style));
    std::stop_source cancelled;
    cancelled.request_stop();
    CHECK(!source.load(first, cancelled.get_token()));

    const auto read = [&](TileId id, unsigned x) {
      for (int i = 0; i < 12; ++i) {
        const auto tile = source.load(id, {});
        if (!tile || !pixel(*tile, x, 32, {255, 0, 0, 255}) ||
            !pixel(*tile, 250 - x, 32, {0, 0, 255, 255})) return false;
      }
      return true;
    };
    auto other = std::async(std::launch::async, read, second, 230);
    CHECK(read(first, 20) && other.get());
    const VectorSource green(root, "Other", style);
    const auto changed = green.load(first, {});
    CHECK(changed && pixel(*changed, 20, 32, {0, 255, 0, 255}));
  }

  // A legal extension field pads an otherwise valid file right up to the
  // encoded cap. One more byte of payload is still well-formed protobuf.
  constexpr std::size_t limit = 1024 * 1024;
  for (const auto size : {limit, limit + 1}) {
    auto bytes = left;
    field(bytes, 16, Bytes(size - left.size() - 5)); // two-byte tag, three-byte length
    CHECK(bytes.size() == size && write_file(files.a, bytes));
    const VectorSource source(root, "Limits", style);
    const auto image = source.load(first, {});
    CHECK(image.has_value() == (size == limit));
    CHECK(render_vector_tile(first, bytes, style).has_value() == (size == limit));
    if (image) CHECK(pixel(*image, 20, 32, {0, 255, 0, 255}));
  }
  CHECK(write_file(files.a, {0x1a, 10, 0}) && write_file(files.b, {}));
  const VectorSource sparse(root, "Sparse", style);
  CHECK(!sparse.load(first, {}));
  const auto empty = sparse.load(second, {});
  CHECK(empty && pixel(*empty, 230, 32, {0, 0, 255, 255}));
  return 0;
}
