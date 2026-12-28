#include "../../src/pdf/reader_flow_internal.hpp"

#include <cmath>
#include <iostream>
#include <limits>

#define CHECK(...) do { if (!(__VA_ARGS__)) { std::cerr << __LINE__ << ": " #__VA_ARGS__ "\n"; return 1; } } while (false)

namespace {
using namespace cgpui;
using namespace cgpui::pdf::detail;

constexpr Rect view{{-20, 16}, {600, 400}};
constexpr double huge = std::numeric_limits<double>::max();
constexpr double nan_value = std::numeric_limits<double>::quiet_NaN();

bool at(Flow a, unsigned page, double fraction) {
  return a.page == page && std::abs(a.fraction - fraction) < 1e-12;
}
} // namespace

int main() {
  SlotBuffer storage;
  CHECK(stride(400, 50) == 212 && stride(400, 100) == 412 && stride(400, 400) == 1612);
  auto slots = visible_slots(storage, {1}, 3, view, 50);
  CHECK(slots.data() == storage.data());
  CHECK(slots.size() == 3);
  for (std::size_t i = 0; i < slots.size(); ++i) {
    const auto [page, bounds] = slots[i];
    CHECK(page == i && bounds.origin.x == -20 && bounds.size.width == 600);
    CHECK(bounds.size.height == 200 && bounds.origin.y == -96.0 + i * 212);
  }
  CHECK(visible_slots(storage, {}, 3, view, 50).size() == 2);
  CHECK(visible_slots(storage, {2}, 3, view, 50).size() == 2);
  CHECK(visible_slots(storage, {}, 1, view, 50).size() == 1);

  // A neighbouring slot touching either viewport edge is still invisible.
  for (double sign : {-1.0, 1.0}) {
    const auto edge = advance({1}, 3, sign * 12, 400, 100);
    CHECK(visible_slots(storage, edge, 3, view, 100).size() == 1);
    slots = visible_slots(storage, advance(edge, 3, sign * 0.25, 400, 100), 3, view, 100);
    CHECK(slots.size() == 2 && slots[0].page == (sign < 0 ? 0 : 1));
    CHECK(slots[1].bounds.origin.y - slots[0].bounds.origin.y == 412);
  }
  CHECK(at(advance({}, 3, 206, 400, 100), 1, -0.5));
  CHECK(at(advance({1}, 3, -206, 400, 100), 1, -0.5));
  CHECK(at(advance({1, -0.5}, 3, -1, 400, 100), 0, 205.0 / 412));

  // At fit and smaller, stop on the centre. When enlarged, scroll to
  // the first and last content pixels even for a single-page document.
  CHECK(at(advance({7}, 8, huge, 400, 50), 7, 0));
  CHECK(at(advance({7}, 8, -huge, 400, 100), 0, 0));
  for (auto count : {1U, 100'000U}) {
    const auto top = advance({}, count, -huge, 400, 200);
    const auto bottom = advance(top, count, huge, 400, 200);
    CHECK(at(top, 0, -200.0 / 812) && at(bottom, count - 1, 200.0 / 812));
    slots = visible_slots(storage, top, count, view, 200);
    CHECK(slots.size() == 1 && slots[0].page == 0 && slots[0].bounds.origin.y == 16);
    slots = visible_slots(storage, bottom, count, view, 200);
    CHECK(slots.size() == 1 && slots[0].page == count - 1 && slots[0].bounds.origin.y == -384);
    CHECK(at(advance(bottom, count, 0, 400, 75), count - 1, 0));
  }

  Flow anchor{99'998};
  for (int i = 0; i < 1000; ++i) anchor = advance(anchor, 100'000, 1e-8, 400, 100);
  CHECK(at(anchor, 99'998, 1e-5 / 412));
  CHECK(at(advance({99999}, 100'000, -412.0 * 99998, 400, 100), 1, 0));
  CHECK(at(advance({5, 0.25}, 10, 0, 768, 375), 5, 0.25));
  CHECK(at(advance({8, 1.5}, 100, 0, 400, 125), 10, -0.5));
  CHECK(at(advance({4, -1.75}, 100, 0, 400, 125), 2, 0.25));
  for (int zoom = 50; zoom <= 400; zoom += 25) {
    for (int i = -16; i < 16; ++i) {
      const Flow a{98765, i / 32.0};
      slots = visible_slots(storage, a, 100'000, view, zoom);
      CHECK(!slots.empty() && slots.size() <= 3);
      bool found = false;
      for (std::size_t j = 0; j < slots.size(); ++j) {
        const auto [page, bounds] = slots[j];
        if (j) CHECK(slots[j - 1].page + 1 == page);
        CHECK(bounds.origin.y < 416 && bounds.origin.y + bounds.size.height > 16);
        if (page == a.page) {
          found = true;
          CHECK(bounds.origin.y + bounds.size.height / 2 == 216 - a.fraction * stride(400, zoom));
        }
      }
      CHECK(found);
    }
  }

  constexpr auto inf = std::numeric_limits<float>::infinity();
  constexpr auto nan_edge = std::numeric_limits<float>::quiet_NaN();
  CHECK(at(advance({9, nan_value}, 3, nan_value, 400, 100), 2, 0));
  CHECK(at(advance({1, 0.25}, 3, inf, 400, 100), 1, 0.25));
  CHECK(at(advance({2, 0.25}, 0, 1, 400, 100), 0, 0));
  CHECK(at(advance({1, huge}, 3, -huge, 400, 100), 0, 0));
  CHECK(!stride(inf, 100) && !stride(nan_edge, 100) && !stride(0, 100));
  CHECK(!stride(65537, 100) && !stride(400, 49) && !stride(400, 401));
  CHECK(visible_slots(storage, {}, 0, view, 100).empty() && visible_slots(storage, {}, 100'001, view, 100).empty());
  CHECK(visible_slots(storage, {}, 1, {{}, {nan_edge, 32}}, 100).empty());
  CHECK(visible_slots(storage, {}, 1, {{0, inf}, {32, 32}}, 100).empty());
  CHECK(visible_slots(storage, {1, -0.5}, 3, {{}, {32, 32}}, 400).size() == 2);
  return 0;
}
