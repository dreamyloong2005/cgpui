#include "../../examples/scene_gltf/viewer.hpp"
#include "cgpui/scene3d/gltf.hpp"
#include "cgpui/ui/runtime_context.hpp"
#include "cgpui/ui/runtime_diagnostics.hpp"
#include "cgpui/ui/test_app.hpp"
#include "gltf_texture_fixture.hpp"

#include <atomic>
#include <chrono>
#include <condition_variable>
#include <iostream>
#include <mutex>
#include <semaphore>
#include <thread>
#include <utility>

namespace {
using namespace cgpui;
using namespace lab::model;
using namespace gltf_fixture;
using namespace std::chrono_literals;

#define CHECK(...) do { if (!(__VA_ARGS__)) { std::cerr << __LINE__ << ": " #__VA_ARGS__ "\n"; return false; } } while (false)

LoadResult sample(std::uint32_t id) {
  const auto [json, binary] = textured({corners()});
  auto meshes = scene3d::load_gltf(json, "mesh.bin", binary);
  if (!meshes) return std::unexpected(meshes.error());
  meshes->front().id = id;
  return prepare_preview(std::move(*meshes));
}

bool jobs_test() {
  TestApp app;
  auto window = app.open_window(WindowOptions{}, std::make_unique<Viewer>());
  ModelJobs jobs;
  const auto task_records = [&] {
    std::size_t count = 0;
    window.window().with_context([&](const WindowRuntimeContext& cx) {
      count = cx.diagnostics_snapshot().task_count;
    });
    return count;
  };
  const auto baseline = task_records();
  const auto request = [&](Load load) {
    window.window().with_context([&](const WindowRuntimeContext& cx) { jobs.replace(cx, std::move(load)); });
  };
  const auto idle = [&] {
    const auto until = std::chrono::steady_clock::now() + 5s;
    do {
      app.drain_task_completions();
      if (!jobs.stats().active && !jobs.stats().queued) return true;
      std::this_thread::sleep_for(1ms);
    } while (std::chrono::steady_clock::now() < until);
    return false;
  };
  struct Gate {
    std::binary_semaphore started{0}, release{0};
    std::stop_token token;
    std::weak_ptr<const scene3d::PreparedModel> old;
    std::atomic_uint skipped{0};
  };
  auto gate = std::make_shared<Gate>();
  request([gate](std::stop_token stop) -> LoadResult {
    // Intentionally complete the old source despite the replacement.
    auto value = sample(1);
    if (value) gate->old = *value;
    gate->token = stop;
    gate->started.release();
    if (!gate->release.try_acquire_for(5s)) return std::unexpected(Error{});
    return value;
  });
  CHECK(gate->started.try_acquire_for(5s) && !gate->old.expired() && !gate->token.stop_requested());
  for (int i = 0; i < 100; ++i)
    request([gate](std::stop_token) { ++gate->skipped; return sample(2); });
  const auto owner = std::this_thread::get_id();
  request([owner](std::stop_token stop) -> LoadResult {
    if (std::this_thread::get_id() == owner || stop.stop_requested()) return std::unexpected(Error{});
    return sample(77);
  });
  auto stats = jobs.stats();
  CHECK(gate->token.stop_requested() && stats.cancelled == 1 && stats.active == 1 && stats.queued == 1);
  CHECK(stats.read_bytes && stats.decoded_bytes && !jobs.take());
  gate->release.release();
  CHECK(idle() && gate->old.expired() && !gate->skipped);
  stats = jobs.stats();
  CHECK(stats.started == 2 && stats.stale == 1 && stats.peak_active == 1 && stats.peak_queued == 1);
  CHECK(!stats.read_bytes && !stats.decoded_bytes);
  auto done = jobs.take();
  CHECK(done && *done && !jobs.take());
  const auto& prepared = **done;
  CHECK(prepared->mesh_count() == 1 && prepared->triangle_count() == 1);
  CHECK(stats.stale_bytes == prepared->retained_bytes() && stats.stale_bytes >= 3 * sizeof(SceneVertex) + 28);
  scene3d::SceneView left({1}), right({2});
  CHECK(left.set_model(prepared) && right.set_model(prepared));
  CHECK(left.layout({{}, {200, 200}}) && right.layout({{}, {400, 200}}));
  CHECK(left.pick({100, 100}) == 77 && right.pick({200, 100}) == 77);
  CHECK(left.pass()->atlas == right.pass()->atlas && &left.pass()->vertices == &right.pass()->vertices);
  CHECK(left.pass()->clip_from_world[0] == 2 * right.pass()->clip_from_world[0]);
  const auto prior = left.pass();
  CHECK(!left.set_model({}) && left.pass() == prior);

  request([](std::stop_token) { return sample(3); });
  CHECK(idle());
  jobs.cancel(); // A completed, not yet installed result is also obsolete.
  CHECK(!jobs.take());
  request([](std::stop_token) -> LoadResult { throw 1; });
  CHECK(idle());
  const auto error = jobs.take();
  CHECK(error && !*error && !error->error().message.empty());
  // Unlike the superseded burst above, every request must actually run.
  for (unsigned i = 1; i <= 64; ++i) {
    request([i](std::stop_token) { return sample(i); });
    CHECK(idle());
    const auto loaded = jobs.take();
    CHECK(loaded && *loaded);
  }
  CHECK(jobs.stats().started == 68);
  CHECK(task_records() == baseline);
  return true;
}

bool shutdown_test() {
  std::binary_semaphore started{0};
  std::atomic_bool stopped = false;
  ModelJobs jobs; // Deliberately outlives the runtime like the application root.
  {
    TestApp app;
    auto window = app.open_window(WindowOptions{}, std::make_unique<Viewer>());
    window.window().with_context([&](const WindowRuntimeContext& cx) {
      jobs.replace(cx, [&](std::stop_token stop) -> LoadResult {
        std::mutex m;
        std::condition_variable_any cv;
        std::unique_lock held(m);
        started.release();
        cv.wait_for(held, stop, 5s, [] { return false; });
        stopped = stop.stop_requested();
        return std::unexpected(Error{});
      });
    });
    CHECK(started.try_acquire_for(5s));
  }
  CHECK(stopped && !jobs.take());
  return true;
}
} // namespace

int main() { return jobs_test() && shutdown_test() ? 0 : 1; }
