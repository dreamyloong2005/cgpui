#include "vulkan_damage_sequence_test_support.hpp"

#include <array>
#include <cstdio>

#define CHECK(expr) do { if (!(expr)) { std::fprintf(stderr, "sequence:%d\n", __LINE__); return 1; } } while (false)

int main() {
  using cgpui_test::DamageSequence;
  DamageSequence a, b;
  CHECK(!a.observe(0, 0, true, true)); // cold, including position zero
  CHECK(a.observe(0, 0, false, true) == 0);
  CHECK(!a.observe(0, 0, true, true));
  CHECK(!a.observe(1, 0, false, true));
  CHECK(a.observe(1, 0, true, true) == 0);
  CHECK(!a.observe(2, 3, true, true));
  CHECK(a.observe(2, 3, false, true) == 0);
  CHECK(b.observe(2, 0, false, true) == 0);
  CHECK(a.observe(3, 3, false, true) == 0);
  CHECK(!a.observe(4, 0, true, true)); // first geometry is always a full seed
  CHECK(a.observe(4, 0, false, true) == 0);
  CHECK(b.observe(4, 0, true, true) == 0);
  CHECK(a.observe(5, 0, true, true) == 3);
  CHECK(a.observe(6, 0, true, true) == 0);

  for (unsigned layer = 1; layer <= 3; ++layer) {
    for (unsigned other = 1; other <= 3; ++other) {
      for (unsigned first_measured = 0; first_measured <= 6; ++first_measured) {
        DamageSequence sequence;
        const std::array layers{0u, 0u, layer, other, 0u, 0u};
        for (unsigned i = 0; i < layers.size(); ++i) {
          const auto result = sequence.observe(i, layers[i], i == 1 || i == 5, i >= first_measured);
          CHECK(result == (i == 5 && first_measured <= 1 && layer == other ? layer : 0));
        }
      }
    }
  }
  CHECK(a.observe(7, 1, false, true) == 0);
  CHECK(a.observe(8, 0, false, true) == 0);
  CHECK(a.observe(8, 0, false, true) == 0); // unchanged position breaks the chain
  CHECK(a.observe(9, 0, true, true) == 0);
  return 0;
}
