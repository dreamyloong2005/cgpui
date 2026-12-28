// CPU-only policy test. Fixture MSL never reaches a graphics driver.
#include "../../src/renderer/metal/metal_compute_reuse_internal.hpp"
#include "metal_fixture.hpp"

#include <algorithm>
#include <iostream>

namespace {
using namespace cgpui;
using Handle = ComputePass::Handle;

struct Target {
  std::weak_ptr<const ComputePass> snapshot;
  std::uint32_t width = 0, height = 0, input_count = 0, output_count = 0;
  std::unique_ptr<unsigned> input, sums, output;
  std::shared_ptr<std::atomic_bool> uploaded;

  bool owns(unsigned id) const {
    return input && sums && output && *input == id && *sums == id + 10 && *output == id + 20;
  }
};

Handle make(unsigned inputs = 65, unsigned bins = 17, unsigned w = 33, unsigned h = 32) {
  static const auto program = ComputeProgram::load(compute_fixture::metal_package()).value();
  const std::vector<std::uint32_t> data(inputs, 7);
  return ComputePass::create({w, h, program, data, bins}).value();
}

Target slot(const Handle& job, unsigned id, bool ready = true) {
  return {job, job->width, job->height, static_cast<unsigned>(job->input.size()), job->output_count,
          std::make_unique<unsigned>(id), std::make_unique<unsigned>(id + 10), std::make_unique<unsigned>(id + 20),
          std::make_shared<std::atomic_bool>(ready)};
}

#define CHECK(...) do { if (!(__VA_ARGS__)) { std::cerr << __LINE__ << ": " #__VA_ARGS__ "\n"; return false; } } while (false)

bool permutations() {
  // Same extent, but two different input lengths and bucket counts.
  const std::array jobs{make(), make(), make(129), make(65,16)};
  std::array order{0U, 1U, 2U, 3U};
  unsigned cases = 0;
  do {
    std::vector<Target> cache, next;
    std::array<Handle, 4> requests{};
    for (unsigned i = 0; i < jobs.size(); ++i) {
      cache.push_back(slot(jobs[i], i));
      requests[i] = jobs[order[i]];
    }
    detail::metal_assign_compute_targets(cache, requests, next);
    CHECK(cache.empty() && next.size() == jobs.size());
    for (unsigned i = 0; i < jobs.size(); ++i) {
      CHECK(next[i].owns(order[i]) && next[i].snapshot.lock() == requests[i]);
      CHECK(next[i].uploaded && next[i].uploaded->load() && !requests[i]->dispatches());
    }
    ++cases;
  } while (std::next_permutation(order.begin(), order.end()));
  return cases == 24;
}

bool replacement() {
  const auto a = make(), b = make(), c = make(129);
  std::vector<Target> cache, next;
  cache.push_back(slot(a, 1));
  cache.push_back(slot(b, 2, false));
  cache.push_back(slot(c, 3));
  cache.push_back(slot(make(65,16), 4));
  CHECK(cache.back().snapshot.expired());
  auto late = cache[1].uploaded;
  const std::array requests{make(65,16), make(), make(129), a};
  detail::metal_assign_compute_targets(cache, requests, next);
  CHECK(next[0].owns(4) && next[1].owns(2) && next[2].owns(3) && next[3].owns(1));
  CHECK(!next[0].uploaded && !next[1].uploaded && !next[2].uploaded && next[3].uploaded->load());
  // Late success for b cannot confirm the replacement's upload.
  next[1].uploaded = std::make_shared<std::atomic_bool>(false);
  late->store(true);
  cache.swap(next);
  const std::array shrink{requests[1]};
  detail::metal_assign_compute_targets(cache, shrink, next);
  CHECK(next.size() == 1 && next[0].owns(2) && !next[0].uploaded->load());
  cache.swap(next);
  detail::metal_assign_compute_targets(cache, {}, next);
  return cache.empty() && next.empty();
}

bool incompatible() {
  const auto original = make();
  for (const auto& other : {make(64), make(66), make(65,16), make(65,18), make(65,17,32,33)}) {
    std::vector<Target> cache, next;
    cache.push_back(slot(original, 1));
    const std::array requests{other};
    detail::metal_assign_compute_targets(cache, requests, next);
    CHECK(next.size() == 1 && next[0].snapshot.lock() == other && !next[0].uploaded);
    CHECK(!next[0].width && !next[0].input && !next[0].sums && !next[0].output);
  }
  return true;
}
} // namespace

int main() { return permutations() && replacement() && incompatible() ? 0 : 1; }
