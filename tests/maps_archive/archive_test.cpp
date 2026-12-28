#include "cgpui/maps/archive.hpp"
#include "archive_fixture.hpp"

#include <algorithm>
#include <chrono>
#include <filesystem>
#include <fstream>
#include <future>
#include <iostream>
#include <span>
#include <stdexcept>
#include <string_view>
#include <vector>

#define CHECK(...) do { if (!(__VA_ARGS__)) { std::cerr << __LINE__ << ": " #__VA_ARGS__ "\n"; return 1; } } while (false)

namespace {
namespace fs = std::filesystem;
using namespace cgpui::maps;
using namespace archive_fixture;
constexpr TileId first{10, 100, 1}, second{10, 1, 100};

void set32(std::span<std::uint8_t> bytes, std::size_t offset, std::uint32_t value) {
  for (int i = 0; i < 4; ++i)
    bytes[offset + i] = static_cast<std::uint8_t>(value >> (8 * i));
}

struct Fixture {
  fs::path root;
  fs::path file = root / "tiles.zip";
  ~Fixture() {
    std::error_code ec;
    fs::remove(file, ec);
    fs::remove(root, ec);
  }
  bool save(std::span<const std::uint8_t> bytes) const {
    std::ofstream out(file, std::ios::binary | std::ios::trunc);
    out.write(reinterpret_cast<const char*>(bytes.data()), static_cast<std::streamsize>(bytes.size()));
    out.close();
    return out.good();
  }
  bool rejected(const char* credit = "Survey") const {
    try {
      ArchiveSource source(file, credit);
      return false;
    } catch (const std::invalid_argument&) { return true; }
  }
};

bool stripes(const TileSource& source, TileId id, int left) {
  const auto tile = source.load(id, {});
  if (!tile || tile->format != cgpui::ImageFormat::rgba8_unorm || tile->width != 256 ||
      tile->height != 256 || tile->stride != 1024 || tile->pixels.size() != 256 * 1024)
    return false;
  for (int row : {0, 255}) {
    const auto i = row * tile->stride;
    if (tile->pixels[i] != left || tile->pixels[i + 4] != 255 - left || tile->pixels[i + 7] != 255)
      return false;
  }
  return true;
}
} // namespace

int main() {
  const auto root = fs::temp_directory_path() /
      ("cgpui-archive-" + std::to_string(std::chrono::steady_clock::now().time_since_epoch().count()));
  CHECK(fs::create_directory(root));
  const Fixture f{root};
  CHECK(f.rejected() && f.save(zip) && f.rejected(""));
  const ArchiveSource source(f.file, "Survey");
  CHECK(source.attribution() == "Survey");
  CHECK(stripes(source, first, 255) && stripes(source, second, 0));
  CHECK(!source.load({10, 1, 1}, {}) && !source.load({0, 0, 1}, {}) && !source.load({99, 0, 0}, {}));
  std::stop_source stop;
  stop.request_stop();
  CHECK(!source.load(first, stop.get_token()));
  const auto read = [&](TileId id, int left) {
    for (int i = 0; i < 12; ++i) if (!stripes(source, id, left)) return false;
    return true;
  };
  auto worker = std::async(std::launch::async, read, first, 255);
  CHECK(read(second, 0) && worker.get());

  // Modify the file after indexing. A different valid PNG of the same size
  // must not be accepted just because its IHDR and PNG checksums are valid.
  auto swapped = zip;
  std::copy_n(zip.begin() + next_data, png_size, swapped.begin() + data);
  CHECK(f.save(swapped) && !source.load(first, {}) && stripes(source, second, 0));
  const auto bad_header = [&](std::size_t offset) {
    auto bytes = zip;
    bytes[offset] ^= 1;
    return f.save(bytes) && !source.load(first, {});
  };
  CHECK(bad_header(0) && bad_header(6) && bad_header(8));      // signature, flags, method
  CHECK(bad_header(14) && bad_header(18) && bad_header(22));   // CRC and lengths
  CHECK(bad_header(30) && bad_header(44));                    // name and extra field length
  CHECK(f.save(std::span(zip).first(end_record)) && !source.load(first, {}) && f.rejected());
  CHECK(f.save(std::span(zip).first(12)) && f.rejected());

  // Malformed PNG with a matching ZIP CRC (Python zlib.crc32).
  auto malformed = zip;
  malformed[data] = 0;
  set32(malformed, 14, 0x5d317238U);
  set32(malformed, central + 16, 0x5d317238U);
  CHECK(f.save(malformed));
  const ArchiveSource invalid_png(f.file, "Survey");
  CHECK(!invalid_png.load(first, {}) && stripes(invalid_png, second, 0));

  // These errors must fail at open, without waiting for a particular tile.
  const auto bad_index = [&](std::size_t offset, std::uint8_t value) {
    auto bytes = zip;
    bytes[offset] = value;
    return f.save(bytes) && f.rejected();
  };
  CHECK(bad_index(end_record, 0) && bad_index(end_record + 4, 1));  // missing end, split disk
  CHECK(bad_index(end_record + 10, 3) && bad_index(end_record + 12, 135));
  CHECK(bad_index(end_record + 19, 255) && bad_index(end_record + 20, 0)); // bounds, trailing bytes
  CHECK(bad_index(central, 0) && bad_index(central + 6, 45));
  CHECK(bad_index(central + 8, 1) && bad_index(central + 8, 8));     // encryption, data descriptor
  CHECK(bad_index(central + 10, 8) && bad_index(central + 34, 1));   // deflate, nonzero disk
  CHECK(bad_index(central + 20, 110) && bad_index(central + 29, 255)); // sizes and name length
  CHECK(bad_index(next_central + 42, 1) && bad_index(next_central + 45, 255)); // overlap, out of range
  auto zip64 = zip;
  zip64[central + 58] = 1; // ZIP64 extra field
  zip64[central + 59] = 0;
  CHECK(f.save(zip64) && f.rejected());
  zip64 = zip;
  set32(zip64, end_record + 8, 0xffffffffU);
  CHECK(f.save(zip64) && f.rejected());
  for (std::string_view path : {"10/1/100.png", "../100/1.png", "/0/100/1.png", "10\\100/1.png",
                                "10/010/1.png", "21/100/1.png", "1/1000/1.png", "10/100/1.jpg"}) {
    CHECK(path.size() == 12);
    auto renamed = zip;
    std::ranges::copy(path, renamed.begin() + 30);
    std::ranges::copy(path, renamed.begin() + central + 46);
    CHECK(f.save(renamed) && f.rejected());
  }

  // Pad only the second tile, preserving ZIP lengths, offsets and CRC.
  // The 1 MiB limit is an index check, not a side effect of bounds checks.
  constexpr std::uint32_t limit = 1024 * 1024;
  for (auto size : {limit, limit + 1}) {
    std::vector<std::uint8_t> padded(zip.begin(), zip.end());
    const auto crc = size == limit ? 0x1ed6d4ffU : 0xff1ed6d4U;
    for (auto offset : {std::size_t{157 + 14}, next_central + 16}) {
      set32(padded, offset, crc);
      set32(padded, offset + 4, size);
      set32(padded, offset + 8, size);
    }
    set32(padded, end_record + 16, static_cast<std::uint32_t>(central + size - png_size));
    padded.insert(padded.begin() + central, size - png_size, 0);
    CHECK(f.save(padded) && f.rejected() == (size > limit));
  }
  return 0;
}
