#include "../../examples/scene_gltf/jobs.hpp"
#include "cgpui/ui/runtime_context.hpp"
#include "cgpui/ui/runtime_diagnostics.hpp"
#include "cgpui/ui/test_app.hpp"

#include <chrono>
#include <iostream>
#include <memory>
#include <semaphore>
#include <thread>
#include <utility>

namespace {
using namespace cgpui;
using namespace lab::model;
using namespace std::chrono_literals;

#define CHECK(...) do { if (!(__VA_ARGS__)) { std::cerr << __LINE__ << ": " #__VA_ARGS__ "\n"; return false; } } while (false)

struct Empty final : View {
  void paint(PaintList&, Size) override {}
};

struct Gate {
  std::binary_semaphore started{0}, release{0};
  std::stop_token token;

  LoadResult wait(std::stop_token stop) {
    token = stop;
    started.release();
    // A slow loader may return even after the source or viewer went away.
    if (!release.try_acquire_for(5s)) return std::unexpected(Error{});
    return std::unexpected(Error{ErrorCode::asset_io_failed, "old"});
  }
};

bool until(auto ready) {
  const auto limit = std::chrono::steady_clock::now() + 5s;
  do {
    if (ready()) return true;
    std::this_thread::sleep_for(1ms);
  } while (std::chrono::steady_clock::now() < limit);
  return false;
}

RuntimeDiagnosticsSnapshot snapshot(const TestAppWindow& window) {
  RuntimeDiagnosticsSnapshot result;
  window.window().with_context([&](const WindowRuntimeContext& cx) { result = cx.diagnostics_snapshot(); });
  return result;
}

void request(ModelJobs& jobs, const TestAppWindow& owner, Load load) {
  owner.window().with_context([&](const WindowRuntimeContext& cx) { jobs.replace(cx, std::move(load)); });
}

bool move_while_loading() {
  TestApp app;
  const auto a = app.open_window({}, std::make_unique<Empty>());
  const auto b = app.open_window({}, std::make_unique<Empty>());
  const auto gate = std::make_shared<Gate>();
  {
    ModelJobs jobs;
    request(jobs, a, [gate](std::stop_token stop) { return gate->wait(stop); });
    CHECK(gate->started.try_acquire_for(5s));
    request(jobs, b, [](std::stop_token) -> LoadResult {
      return std::unexpected(Error{ErrorCode::asset_io_failed, "new"});
    });
    CHECK(gate->token.stop_requested() && jobs.stats().queued == 1);
    CHECK(a.dispatch_platform_event(WindowCloseRequested{}) && !a.active());
    app.run_until_parked();
    const auto before = b.render_snapshot().present_count;
    gate->release.release();
    CHECK(until([&] {
      app.drain_task_completions();
      return !jobs.stats().active && !jobs.stats().queued;
    }));
    app.run_until_parked();
    const auto stats = jobs.stats();
    CHECK(stats.started == 2 && stats.stale == 1 && !stats.read_bytes && !stats.decoded_bytes);
    const auto loaded = jobs.take();
    CHECK(loaded && !*loaded && loaded->error().message == "new" && !jobs.take());
    CHECK(b.render_snapshot().present_count == before + 1);
    CHECK(!snapshot(b).task_count && snapshot(b).task_group_count == 1);
  }
  CHECK(!snapshot(b).task_group_count);
  return true;
}

bool destroy_while_loading() {
  TestApp app;
  const auto window = app.open_window({}, std::make_unique<Empty>());
  for (int i = 0; i < 32; ++i) {
    auto gate = std::make_shared<Gate>();
    std::size_t frames = 0;
    const bool queued = i % 2 != 0;
    {
      ModelJobs jobs;
      request(jobs, window, [gate](std::stop_token stop) { return gate->wait(stop); });
      CHECK(gate->started.try_acquire_for(5s));
      app.run_until_parked();
      frames = window.render_snapshot().present_count;
      if (queued) {
        gate->release.release();
        CHECK(until([&] { return snapshot(window).queued_task_count == 1; }));
      }
      CHECK(snapshot(window).task_count == 1 && snapshot(window).task_group_count == 1);
    }
    const auto retired = snapshot(window);
    CHECK(!retired.task_count && !retired.queued_task_count && !retired.task_group_count);
    if (!queued) {
      CHECK(gate->token.stop_requested());
      gate->release.release();
    }
    std::weak_ptr<Gate> released = gate;
    gate.reset();
    CHECK(until([&] { return released.expired(); }));
    app.run_until_parked();
    CHECK(window.render_snapshot().present_count == frames && !snapshot(window).task_count);
  }
  return true;
}
} // namespace

int main() { return move_while_loading() && destroy_while_loading() ? 0 : 1; }
