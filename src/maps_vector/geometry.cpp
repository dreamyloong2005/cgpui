#include "decode_internal.hpp"

#include <algorithm>

namespace cgpui::maps::mvt {
namespace {
using Words = std::span<const std::uint32_t>;

struct Vertex {
  std::int64_t x, y;
  bool operator==(const Vertex&) const = default;
};

std::int64_t delta(std::uint32_t word) {
  const std::int64_t magnitude = word >> 1;
  return word & 1U ? -magnitude - 1 : magnitude;
}

// Twice the signed area fits in int64 under the coordinate and vertex
// caps. Determine winding before lossy projection to tile pixels.
std::int64_t cross(Vertex a, Vertex b) {
  return a.x * b.y - a.y * b.x;
}

struct Bounds {
  Vertex low, high;
  void include(Vertex p) {
    low = {std::min(low.x, p.x), std::min(low.y, p.y)};
    high = {std::max(high.x, p.x), std::max(high.y, p.y)};
  }
  bool contains(Bounds other) const {
    return low.x <= other.low.x && low.y <= other.low.y &&
           high.x >= other.high.x && high.y >= other.high.y;
  }
};

struct Cursor {
  Tile& tile;
  std::int64_t extent;
  Words words;
  Vertex position{};
  std::size_t points = 0;

  std::uint32_t command(unsigned id) {
    if (words.empty() || (words.front() & 7U) != id || !(words.front() >> 3))
      throw DecodeError{"invalid MVT geometry command"};
    const auto count = words.front() >> 3;
    words = words.subspan(1);
    if (id != 7 && (count > words.size() / 2 || count > max_item_points - points ||
                    count > 32768 - tile.points))
      throw DecodeError{"invalid MVT vertex count"};
    return count;
  }

  // command() has already checked that every pair of parameters exists.
  void append(std::vector<Point>& path) {
    if (++points % 256 == 0) check_stop(tile.stop);
    ++tile.points;
    position.x += delta(words[0]);
    position.y += delta(words[1]);
    words = words.subspan(2);
    if (position.x < -extent || position.x > 2 * extent ||
        position.y < -extent || position.y > 2 * extent)
      throw DecodeError{"MVT coordinate outside supported gutter"};
    const auto factor = 256.0 / static_cast<double>(extent);
    path.push_back({static_cast<float>(position.x * factor), static_cast<float>(position.y * factor)});
  }
};

} // namespace

void decode_geometry(Tile& tile, Item& item, std::uint32_t extent, Words words) {
  Cursor cursor{tile, extent, words};
  if (item.shape == Shape::marker) {
    const auto count = cursor.command(1);
    auto& path = item.paths.emplace_back();
    path.reserve(count);
    for (std::uint32_t i = 0; i < count; ++i) cursor.append(path);
    if (!cursor.words.empty()) throw DecodeError{"extra MVT point commands"};
    return;
  }

  std::optional<Bounds> shell;
  while (!cursor.words.empty()) {
    if (cursor.command(1) != 1) throw DecodeError{"expected one MVT MoveTo"};
    auto& path = item.paths.emplace_back();
    cursor.append(path);
    const auto first = cursor.position;
    Bounds bounds{first, first};
    std::int64_t area = 0;
    const auto count = cursor.command(2);
    for (std::uint32_t i = 0; i < count; ++i) {
      const auto previous = cursor.position;
      cursor.append(path);
      if (cursor.position == previous) throw DecodeError{"zero length MVT LineTo"};
      area += cross(previous, cursor.position);
      bounds.include(cursor.position);
    }
    if (item.shape == Shape::line) continue;
    if (count < 2 || cursor.position == first || cursor.command(7) != 1)
      throw DecodeError{"invalid MVT polygon closure"};
    // ClosePath joins endpoints but does NOT reset the delta cursor.
    area += cross(cursor.position, first);
    if (!area) throw DecodeError{"zero area MVT ring"};
    if (area > 0) shell = bounds; // Clockwise in y-down screen coordinates.
    else if (!shell || !shell->contains(bounds)) throw DecodeError{"invalid MVT hole bounds"};
  }
}

} // namespace cgpui::maps::mvt
