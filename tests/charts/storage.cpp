// Opt-in executable only. Never link these replacements into library or test targets.
#include "cgpui/raster/batch.hpp"

#include <array>
#include <cstddef>
#include <cstdint>
#include <cstdlib>
#include <iostream>
#include <new>

namespace {
struct Allocations {
  std::size_t calls = 0, bytes = 0;
};
thread_local Allocations* active = nullptr;
} // namespace

// Successful ordinary new/new[] requests on this thread, not peak memory,
// allocation overhead, aligned new, direct malloc or GPU resources.
void* operator new(std::size_t size) {
  void* data = std::malloc(size ? size : 1);
  if (!data) throw std::bad_alloc{};
  if (active) {
    ++active->calls;
    active->bytes += size;
  }
  return data;
}
void* operator new[](std::size_t size) { return ::operator new(size); }
void operator delete(void* ptr) noexcept { std::free(ptr); }
void operator delete[](void* ptr) noexcept { std::free(ptr); }
void operator delete(void* ptr, std::size_t) noexcept { std::free(ptr); }
void operator delete[](void* ptr, std::size_t) noexcept { std::free(ptr); }

namespace {
using namespace cgpui;
constexpr unsigned width = 1024, height = 422;
constexpr unsigned columns = width / 8, rows = (height + 7) / 8;

struct Case {
  const char* name;
  float alpha;
  unsigned mixed_columns;
};
constexpr Case cases[]{
    {"opaque", 1, 0}, {"mixed_eighth", 1, columns / 8},
    {"mixed_all", 1, columns}, {"translucent", 0.5F, columns}};

// Two closely spaced extrema per 8 px column. Both strokes cross every
// tile row, including the last six pixels. The second stroke overlaps the
// first on the left edge but leaves its right edge untouched.
void draw(raster::Batch& batch, Case mode) {
  const Color blue{0, 0, 1, mode.alpha}, orange{1, 0.5F, 0, 0.5F};
  const auto trace = [&](unsigned i, float offset, Color ink) {
    const float x = static_cast<float>(i * 8) + offset;
    batch.line({x, -2}, {x, height + 2}, 1.7F, ink);
  };
  for (unsigned i = 0; i < columns; ++i) trace(i, 3.5F, blue);
  for (unsigned i = 0; i < columns; ++i)
    trace(i, 3.25F, i < mode.mixed_columns ? orange : blue);
}

bool run(Case mode) {
  raster::Batch batch;
  Allocations totals;
  active = &totals;
  const bool ready = batch.reset(width, height);
  if (ready) draw(batch, mode);
  active = nullptr;
  const auto& image = batch.bitmap;
  if (!ready || image.stride != 4 * width || image.pixels.size() != width * height * 4)
    return false;

  std::uint64_t hash = 14695981039346656037ULL;
  for (auto value : image.pixels) hash = (hash ^ value) * 1099511628211ULL;
  std::array<bool, columns * rows> edge{}, mixed{};
  unsigned nonzero = 0, edge_tiles = 0, mixed_tiles = 0;
  for (unsigned y = 0; y < height; ++y) {
    for (unsigned x = 0; x < width; ++x) {
      const auto* p = image.pixels.data() + y * image.stride + 4 * x;
      if (!p[3]) continue;
      ++nonzero;
      const unsigned tile = y / 8 * columns + x / 8;
      if (p[3] < 255) {
        edge[tile] = true;
        if (p[0] && p[2]) mixed[tile] = true;
      }
    }
  }
  for (bool hit : edge) edge_tiles += hit;
  for (bool hit : mixed) mixed_tiles += hit;
  const bool ok = totals.calls && totals.bytes >= image.pixels.size() &&
      nonzero == 3 * columns * height && edge_tiles == columns * rows &&
      mixed_tiles == mode.mixed_columns * rows;
  std::cout << "charts.storage group=" << mode.name << " plot=1024x422 renderer=none"
            << " new_calls=" << totals.calls << " requested_bytes=" << totals.bytes
            << " nonzero_alpha=" << nonzero << " edge_tiles=" << edge_tiles
            << " mixed_tiles=" << mixed_tiles << " rgba_fnv1a64=" << hash
            << " checks=" << (ok ? "ok" : "failed") << '\n';
  return ok;
}
} // namespace

int main() {
  for (auto mode : cases)
    if (!run(mode)) return 1;
  return 0;
}
