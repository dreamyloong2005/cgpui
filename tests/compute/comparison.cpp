#include "cases.hpp"
#include "../support/linear_pixel_check.hpp"

namespace lab::compute {
namespace {
using Pixel = std::array<std::uint8_t, 4>;
constexpr Pixel blue{0,0,255,255}, green{0,255,0,255}, white{255,255,255,255}, black{0,0,0,255};

Pixel sample(const Case& item, unsigned column, unsigned y) {
  const auto value = item.bins[column * item.bins.size() / 33];
  if (item.mode == Mode::bars) return y + value >= 32 ? green : black;
  // A column exposes all 32 bits, not a quantized bar or a color hash.
  return value & (1u << y) ? white : black;
}
} // namespace

Case histogram(const Programs& programs, Mode mode, unsigned length, unsigned seed) {
  Case item{.mode = mode};
  std::vector<std::uint32_t> input(length);
  const std::uint32_t factor = mode == Mode::bars ? 32 : seed * 2 + 3;
  for (std::uint32_t i = 0; i < length; ++i) {
    auto& value = input[i];
    // Keep the final bucket exclusive to the last lane for the count case.
    // The weighted case intentionally overflows both multiply and add.
    if (mode == Mode::count) {
      const auto bin = i + 1 == length ? 16u : (i * 7 + seed) % 13;
      value = bin - factor;
      ++item.bins[bin];
    } else if (mode == Mode::weighted) {
      value = (i + seed) * 0x9e3779b9u;
      item.bins[(value ^ i) % 17] += std::uint32_t(std::uint64_t(value) * factor + 59);
    } else {
      value = i % 4 == 0 ? UINT32_MAX : (i * 3 + seed) % 19;
      if (value < item.bins.size()) ++item.bins[value];
    }
  }
  item.pass = cgpui::ComputePass::create({.width = 33, .height = 32,
      .program = programs[static_cast<unsigned>(mode)], .input = input,
      .output_count = 17, .user = {factor,59}}).value_or(nullptr);
  return item;
}

bool compare(const cgpui::RendererFramePixels& pixels, std::span<const Case> row, unsigned scale) {
  cgpui_test::LinearPixelCheck check{pixels, "compute"};
  for (unsigned v = 0; v < 68 * scale; ++v) {
    for (unsigned u = 0; u < 144 * scale; ++u) {
      const unsigned x = u / scale, y = v / scale;
      auto expected = blue;
      if (y < 32 && x / 36 < row.size() && x % 36 < 33)
        expected = sample(row[x / 36], x % 36, y);
      if (x >= 2 && x < 30 && y >= 36) expected = sample(row[0], x, y - 36);
      if (x >= 44 && x < 52 && y >= 44 && y < 52) expected = green;
      if (!check.match(u, v, expected, 1)) return false;
    }
  }
  std::cout << "compute.reference scale=" << scale << " bins=" << 17 * row.size()
            << " pixels=" << check.count << " max_linear_byte_error=" << check.peak << '\n';
  return true;
}

} // namespace lab::compute
