// Exercise the actual cache reservation algorithm without ObjC or a GPU.
#include "../../src/renderer/metal/metal_filter_reuse_internal.hpp"

#include <algorithm>
#include <array>
#include <iostream>

namespace {
using namespace cgpui;
using Handle = ImageFilter::Handle;
struct Target {
  std::weak_ptr<const ImageFilter> snapshot;
  std::uint32_t width = 0, height = 0;
  std::unique_ptr<unsigned> allocation;
  std::shared_ptr<std::atomic_bool> uploaded;
};

Handle make(std::uint32_t w, std::uint32_t h) {
  return ImageFilter::create(w, h, std::vector<std::uint8_t>(w * h * 4)).value();
}

Target slot(const Handle& handle, unsigned id, bool ready = true) {
  return {handle, handle->width, handle->height, std::make_unique<unsigned>(id),
          std::make_shared<std::atomic_bool>(ready)};
}

#define CHECK(...) do { if (!(__VA_ARGS__)) { std::cerr << __LINE__ << ": " #__VA_ARGS__ "\n"; return false; } } while (false)

bool permutations() {
  const std::array users{make(7,5), make(7,5), make(5,7), make(7,5)};
  std::array order{0U, 1U, 2U, 3U};
  unsigned cases = 0;
  do {
    std::vector<Target> cache, next;
    std::array<Handle, 4> requests{};
    for (unsigned i = 0; i < users.size(); ++i) {
      cache.push_back(slot(users[i], i, i != 2));
      requests[i] = users[order[i]];
    }
    detail::metal_assign_filter_targets(cache, requests, next);
    CHECK(cache.empty() && next.size() == users.size());
    for (unsigned i = 0; i < users.size(); ++i) {
      CHECK(next[i].allocation && *next[i].allocation == order[i]);
      CHECK(next[i].snapshot.lock() == users[order[i]]);
      CHECK(next[i].uploaded && next[i].uploaded->load() == (order[i] != 2));
    }
    ++cases;
  } while (std::next_permutation(order.begin(), order.end()));
  return cases == 24;
}

bool shrink() {
  const auto last = make(7,5);
  std::vector<Target> cache, next;
  for (unsigned i = 0; i < 3; ++i) cache.push_back(slot(make(7,5), i));
  cache.push_back(slot(last, 3));
  const auto ready = cache.back().uploaded;
  const std::array requests{last};
  detail::metal_assign_filter_targets(cache, requests, next);
  CHECK(cache.empty() && next.size() == 1 && next[0].allocation && *next[0].allocation == 3);
  CHECK(next[0].uploaded == ready && next[0].snapshot.lock() == last);
  return true;
}

bool replacement() {
  const auto a = make(7,5), b = make(7,5), c = make(7,5);
  std::vector<Target> cache, next;
  cache.push_back(slot(a, 1));
  cache.push_back(slot(b, 2, false));
  cache.push_back(slot(make(5,7), 3)); // a weak snapshot with no owner
  CHECK(cache[2].snapshot.expired());
  auto late = cache[1].uploaded;
  std::array requests{c, a, make(5,7), make(1,1)};
  detail::metal_assign_filter_targets(cache, requests, next);
  late->store(true); // completion of B cannot publish C's upload
  CHECK(cache.empty() && next.size() == 4);
  CHECK(next[0].allocation && *next[0].allocation == 2 && !next[0].uploaded);
  CHECK(next[1].allocation && *next[1].allocation == 1 && next[1].uploaded && next[1].uploaded->load());
  CHECK(next[2].allocation && *next[2].allocation == 3 && !next[2].uploaded);
  CHECK(!next[3].allocation && !next[3].width && !next[3].uploaded);

  cache.push_back(slot(c, 4));
  std::array transposed{make(5,7)};
  detail::metal_assign_filter_targets(cache, transposed, next);
  CHECK(cache.empty() && next.size() == 1 && !next[0].allocation);
  cache.push_back(slot(b, 5));
  detail::metal_assign_filter_targets(cache, {}, next);
  return cache.empty() && next.empty();
}
} // namespace

int main() { return permutations() && shrink() && replacement() ? 0 : 1; }
