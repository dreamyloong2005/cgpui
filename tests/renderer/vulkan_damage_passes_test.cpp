#include "vulkan_damage_passes_test_support.hpp"

#include <cstdint>
#include <type_traits>

namespace {
using cgpui_test::DamagePasses;
constexpr VkExtent2D extent{96, 80};
constexpr VkRect2D full{{}, extent}, partial{{7, 9}, {32, 24}};

template<class T = VkFramebuffer>
T target(std::uintptr_t id) {
  if constexpr (std::is_pointer_v<T>) return reinterpret_cast<T>(id);
  else return static_cast<T>(id);
}

DamagePasses sequence(unsigned count, int change = -1, unsigned replacement = 0, VkRect2D area = {}) {
  DamagePasses passes;
  for (int i = 0; i < static_cast<int>(count); ++i) {
    const bool last = (i == 5 && count == 6) || i == 9;
    const auto id = last ? 4 : (i % 4 == 3 ? 2 : i % 4 + 1);
    const VkRect2D texels{{}, i < 4 ? VkExtent2D{23, 19} : VkExtent2D{17, 22}};
    passes.record(target(i == change ? replacement : id),
                  i == change ? area : last || i % 4 == 0 ? full : texels);
  }
  return passes;
}
} // namespace

int main() {
  constexpr VkExtent2D one[]{{23, 19}}, two[]{{23, 19}, {17, 22}}, excess[3]{};
  if (sequence(0).matches(extent, {}) || !sequence(1, 0, 4, partial).matches(extent, {}) ||
      sequence(1, 0, 4, {{90, 0}, {7, 1}}).matches(extent, {})) return 1;
  if (!sequence(6).matches(extent, one) || !sequence(10).matches(extent, two)) return 2;
  for (unsigned n = 0; n <= 12; ++n) {
    const auto passes = sequence(n);
    if (passes.matches(extent, {}) != (n == 1) || passes.matches(extent, one) != (n == 6) ||
        passes.matches(extent, two) != (n == 10) || passes.matches(extent, excess)) return 3;
  }
  for (int i = 0; i != 10; ++i)
    if (sequence(10, i, 5, partial).matches(extent, two)) return 4;
  if (sequence(10, 4, 5, full).matches(extent, two) || sequence(6, 5, 2, full).matches(extent, one) ||
      sequence(6, 2, 2, {{}, {23, 19}}).matches(extent, one) ||
      sequence(6, 3, 2, {{}, {23, 18}}).matches(extent, one)) return 5;
  // Internally consistent extents are insufficient if all three are wrong.
  constexpr VkExtent2D wrong_first[]{{24, 19}, {17, 22}}, wrong_second[]{{23, 19}, {17, 21}};
  if (sequence(10).matches(extent, wrong_first) || sequence(10).matches(extent, wrong_second)) return 6;
  return 0;
}
