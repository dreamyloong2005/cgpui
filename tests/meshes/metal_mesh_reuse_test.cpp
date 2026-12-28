// Exercise the Metal slot policy on all hosts, without submitting fixture code.
#include "../../src/renderer/metal/metal_mesh_reuse_internal.hpp"
#include "fixture.hpp"
#include "metal_fixture.hpp"

#include <algorithm>
#include <iostream>

namespace {
using namespace cgpui;
using Handle = MeshPass::Handle;

struct Target {
  std::weak_ptr<const MeshPass> snapshot;
  std::uint32_t width = 0, height = 0;
  std::unique_ptr<unsigned> color, depth;
  std::shared_ptr<std::atomic_bool> ready;
  bool render = false;

  bool owns(unsigned id) const { return color && depth && *color == id && *depth == id + 100; }
};

Handle make(unsigned width = 7, unsigned height = 5) {
  static const auto program = MeshProgram::load(mesh_fixture::metal_package()).value();
  const mesh_fixture::Triangle triangle;
  return MeshPass::create({.width = width, .height = height, .program = program,
      .vertices = triangle.vertices, .indices = triangle.indices}).value();
}

Target slot(const Handle& mesh, unsigned id, bool ready = true) {
  return {mesh, mesh->width, mesh->height, std::make_unique<unsigned>(id), std::make_unique<unsigned>(id + 100),
          std::make_shared<std::atomic_bool>(ready)};
}

#define CHECK(...) do { if (!(__VA_ARGS__)) { std::cerr << __LINE__ << ": " #__VA_ARGS__ "\n"; return false; } } while (false)

bool permutations() {
  const std::array users{make(), make(), make(5,7), make()};
  std::array order{0U, 1U, 2U, 3U};
  unsigned cases = 0;
  do {
    std::vector<Target> cache, next;
    std::array<Handle, 4> requests{};
    for (unsigned i = 0; i < users.size(); ++i) {
      cache.push_back(slot(users[i], i, i != 1));
      requests[i] = users[order[i]];
    }
    detail::metal_assign_mesh_targets(cache, requests, next);
    CHECK(cache.empty() && next.size() == users.size());
    for (unsigned i = 0; i < users.size(); ++i) {
      CHECK(next[i].owns(order[i]) && next[i].snapshot.lock() == requests[i]);
      CHECK(next[i].render == (order[i] == 1));
      CHECK(next[i].render ? !next[i].ready : next[i].ready && next[i].ready->load());
    }
    ++cases;
  } while (std::next_permutation(order.begin(), order.end()));
  return cases == 24;
}

bool pending_and_failed() {
  const std::array requests{make()};
  std::vector<Target> cache, next;
  cache.push_back(slot(requests.front(), 1, false));
  auto late = cache.front().ready;
  detail::metal_assign_mesh_targets(cache, requests, next);
  CHECK(next[0].owns(1) && next[0].render && !next[0].ready);
  // The replacement failed; late success for the previous command buffer
  // must not make it reusable, even for the exact same snapshot.
  cache.swap(next);
  cache[0].ready = std::make_shared<std::atomic_bool>(false);
  late->store(true);
  detail::metal_assign_mesh_targets(cache, requests, next);
  CHECK(next[0].owns(1) && next[0].render && !next[0].ready);
  cache.swap(next); // missing completion token
  detail::metal_assign_mesh_targets(cache, requests, next);
  CHECK(next[0].render && !next[0].ready);
  cache.swap(next);
  auto completed = cache[0].ready = std::make_shared<std::atomic_bool>(true);
  detail::metal_assign_mesh_targets(cache, requests, next);
  return next[0].owns(1) && !next[0].render && next[0].ready == completed;
}

bool replacement() {
  const auto a = make(), b = make();
  std::vector<Target> cache, next;
  cache.push_back(slot(a, 1));
  cache.push_back(slot(b, 2));
  cache.push_back(slot(make(5,7), 3));
  CHECK(cache.back().snapshot.expired());
  const std::array requests{make(), a, make(5,7), make(1,1)};
  detail::metal_assign_mesh_targets(cache, requests, next);
  CHECK(cache.empty() && next.size() == 4);
  CHECK(next[0].owns(2) && next[0].render && !next[0].ready);
  CHECK(next[1].owns(1) && !next[1].render && next[1].ready);
  CHECK(next[2].owns(3) && next[2].render && !next[2].ready);
  CHECK(!next[3].color && !next[3].depth && next[3].render);
  for (unsigned i = 0; i < requests.size(); ++i) CHECK(next[i].snapshot.lock() == requests[i]);
  cache.swap(next);
  const std::array shrink{a};
  detail::metal_assign_mesh_targets(cache, shrink, next);
  CHECK(next.size() == 1 && next[0].owns(1) && !next[0].render);
  cache.swap(next);
  const std::array transposed{make(5,7)};
  detail::metal_assign_mesh_targets(cache, transposed, next);
  CHECK(next[0].render && !next[0].color && !next[0].depth && !next[0].width && !next[0].ready);
  cache.push_back(slot(b, 4));
  detail::metal_assign_mesh_targets(cache, {}, next);
  return cache.empty() && next.empty();
}
} // namespace

int main() { return permutations() && pending_and_failed() && replacement() ? 0 : 1; }
