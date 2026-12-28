// Compare the in-place planner with an exhaustive assignment oracle. The
// planner must preserve every exact hit, then reuse as many extents as possible.
#include "../../src/renderer/planning/filter_slots_internal.hpp"

#include <algorithm>
#include <array>
#include <iostream>

namespace {
using namespace cgpui;
using Handle = ImageFilter::Handle;
struct Slot {
  unsigned id;
  std::uint32_t w, h;
  std::weak_ptr<const ImageFilter> source;
  bool submitted;
};
using Cache = std::array<Slot, detail::max_frame_filters>;
using Requests = std::span<const Handle>;

detail::FilterSlotView view(const Slot& slot) {
  return {slot.submitted ? slot.w : 0U, slot.h, slot.source};
}

std::pair<unsigned, unsigned> score(const Cache& cache, Requests requests) {
  unsigned exact = 0, reused = 0;
  for (std::size_t i = 0; i < requests.size(); ++i) {
    const auto& s = cache[i];
    const auto& r = requests[i];
    if (!s.submitted || s.w != r->width || s.h != r->height) continue;
    ++reused;
    exact += s.source.lock() == r;
  }
  return {exact, reused};
}

bool verify(Cache cache, Requests requests) {
  auto best = score(cache, requests);
  const auto by_id = [](const auto& a, const auto& b) { return a.id < b.id; };
  while (std::next_permutation(cache.begin(), cache.end(), by_id))
    best = std::max(best, score(cache, requests));
  const auto original = cache;
  detail::order_filter_slots(cache, requests, view);
  if (score(cache, requests) != best) return false;
  std::ranges::sort(cache, by_id);
  for (unsigned i = 0; i < cache.size(); ++i) {
    const auto& s = cache[i];
    const auto& t = original[i];
    if (s.id != i || s.w != t.w || s.h != t.h || s.submitted != t.submitted ||
        s.source.lock() != t.source.lock()) return false;
  }
  return true;
}

Handle make(unsigned w, unsigned h) {
  return ImageFilter::create(w, h, std::vector<std::uint8_t>(w * h * 4)).value();
}
} // namespace

int main() {
  const std::array pool{make(7,5), make(7,5), make(5,7), make(1,1), make(7,5), make(5,7)};
  unsigned cases = 0;
  for (unsigned mask = 0; mask < 16; ++mask) {
    Cache cache{};
    for (unsigned i = 0; i < cache.size(); ++i)
      cache[i] = {i, pool[i]->width, pool[i]->height, pool[i], (mask & (1U << i)) != 0};
    std::array<Handle, 4> requests;
    const auto visit = [&](const auto& self, unsigned n, unsigned used) -> bool {
      ++cases;
      if (!verify(cache, std::span{requests}.first(n))) return false;
      if (n == requests.size()) return true;
      for (unsigned i = 0; i < pool.size(); ++i) {
        if (used & (1U << i)) continue;
        requests[n] = pool[i];
        if (!self(self, n + 1, used | (1U << i))) return false;
      }
      return true;
    };
    if (!visit(visit, 0, 0)) {
      std::cerr << "filter slot order failed: mask=" << mask << " case=" << cases << '\n';
      return 1;
    }
  }
  return cases == 16 * (1 + 6 + 30 + 120 + 360) ? 0 : 2;
}
