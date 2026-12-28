#pragma once

#include <array>
#include <cstdint>
#include <vector>

namespace lab::filters {

using Pixel = std::array<std::uint8_t, 4>;
constexpr int width = 7, height = 5;
using Grid = std::array<Pixel, width * height>;

Grid pattern();
Grid alternate();
Grid recolored();
std::vector<std::uint8_t> bytes(const Grid& image);
Grid filter(const Grid& source, double horizontal, double vertical);
Pixel over(const Grid& image, unsigned x, unsigned y, unsigned zoom, bool linear, int background);

} // namespace lab::filters
