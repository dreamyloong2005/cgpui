#include "survey.hpp"

namespace lab::maps {
namespace {

constexpr cgpui::Color rgb(unsigned packed) {
  return {((packed >> 16) & 255) / 255.f, ((packed >> 8) & 255) / 255.f, (packed & 255) / 255.f};
}

} // namespace

cgpui::maps::VectorStyle survey(bool night) {
  using enum cgpui::maps::Shape;
  return {
      rgb(night ? 0x0b1b32 : 0xc7e6fa),
      {{"*", region, rgb(night ? 0x243b51 : 0xd5dfc9)},
       {"land", region, rgb(night ? 0x1c5555 : 0x88caaa), 1, 0, 20, "shore", "east"},
       {"land", region, rgb(night ? 0x524840 : 0xefd5a1), 1, 0, 20, "shore", "west"},
       {"*", line, rgb(night ? 0x7b8aa4 : 0x697881), 2},
       {"routes", line, rgb(night ? 0x050e1c : 0xffffff), 12},
       {"routes", line, rgb(night ? 0xc7995c : 0xca6324), 6, 0, 3},
       {"routes", line, rgb(night ? 0xeec6ff : 0x8342a0), 6, 4, 20},
       {"*", marker, rgb(night ? 0xffffff : 0x24374c), 5},
       {"ports", marker, rgb(night ? 0x0b1b32 : 0xffffff), 11},
       {"ports", marker, rgb(night ? 0x4decf1 : 0x00659a), 8}}};
}

} // namespace lab::maps
