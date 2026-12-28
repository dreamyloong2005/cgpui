// Exercise the real slot policy with move-only allocation IDs, not SDK resources.
#include "../../src/renderer/metal/metal_native_reuse_internal.hpp"
#include "cgpui/renderer/native_metal.hpp"

#include <algorithm>
#include <array>
#include <iostream>
#include <memory>
#include <vector>

namespace {
using namespace cgpui;
using Handle = NativePass::Handle;

struct Target {
  Handle pass;
  std::unique_ptr<unsigned> output;
  bool owns(unsigned id) const { return output && *output == id; }
};

Handle make(unsigned width = 7, unsigned height = 5) {
  return make_metal_native_pass({width,height}, {}, [](const MetalNativeContext&, void*) noexcept {}).value();
}

Target slot(const Handle& pass, unsigned id) {
  return {pass, std::make_unique<unsigned>(id)};
}

#define CHECK(...) do { if (!(__VA_ARGS__)) { std::cerr << __LINE__ << ": " #__VA_ARGS__ "\n"; return false; } } while (false)

bool permutations() {
  const std::array passes{make(), make(), make(5,7), make()};
  std::array order{0u,1u,2u,3u};
  unsigned cases = 0;
  do {
    std::array<Handle, 4> requests{};
    std::vector<Target> committed, next;
    for (unsigned i = 0; i < passes.size(); ++i) {
      committed.push_back(slot(passes[i], i));
      requests[i] = passes[order[i]];
    }
    detail::metal_assign_native_targets(committed, requests, next);
    CHECK(committed.empty() && next.size() == requests.size());
    for (unsigned i = 0; i < requests.size(); ++i)
      CHECK(next[i].pass == requests[i] && next[i].owns(order[i]));
    ++cases;
  } while (std::next_permutation(order.begin(), order.end()));
  return cases == 24;
}

bool replacement() {
  const auto exact = make();
  std::vector<Target> committed, next;
  committed.push_back(slot(exact, 1));
  committed.push_back(slot(make(), 2));
  committed.push_back(slot(make(5,7), 3));
  const std::weak_ptr<const NativePass> old = committed[1].pass;
  CHECK(!old.expired());
  // The first new pass must not steal slot 1 from the last exact request.
  const std::array requests{make(), make(5,7), make(1,1), exact};
  detail::metal_assign_native_targets(committed, requests, next);
  CHECK(committed.empty() && next.size() == 4 && old.expired());
  for (unsigned i = 0; i < requests.size(); ++i) CHECK(next[i].pass == requests[i]);
  CHECK(next[0].owns(2) && next[1].owns(3) && !next[2].output && next[3].owns(1));
  next[2].output = std::make_unique<unsigned>(4);
  committed.swap(next);
  const std::array shrink{exact};
  detail::metal_assign_native_targets(committed, shrink, next);
  CHECK(committed.empty() && next.size() == 1 && next[0].owns(1) && next[0].pass == exact);
  committed.swap(next);
  const std::array transposed{make(5,7)};
  detail::metal_assign_native_targets(committed, transposed, next);
  CHECK(next.size() == 1 && next[0].pass == transposed[0] && !next[0].output);
  return true;
}

bool empty() {
  std::vector<Target> committed, next;
  const std::array requests{make(), make(5,7)};
  detail::metal_assign_native_targets(committed, requests, next);
  CHECK(committed.empty() && next.size() == requests.size());
  for (unsigned i = 0; i < requests.size(); ++i)
    CHECK(next[i].pass == requests[i] && !next[i].output);
  committed.push_back(slot(make(), 1));
  detail::metal_assign_native_targets(committed, {}, next);
  return committed.empty() && next.empty();
}
} // namespace

int main() { return permutations() && replacement() && empty() ? 0 : 1; }
