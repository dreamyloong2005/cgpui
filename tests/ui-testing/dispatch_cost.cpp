// Manual T1 diagnostic only. Count ordinary C++ allocations on the UI thread,
// not aligned allocations, malloc, platform resources or GPU memory.
#include "cgpui/ui/observation/observer.hpp"
#include "cgpui/ui/runtime_context.hpp"
#include "cgpui/ui/test_app.hpp"
#include "cgpui/ui/window_runtime.hpp"

#include <algorithm>
#include <array>
#include <chrono>
#include <cstdlib>
#include <iostream>
#include <new>

namespace {
struct Allocations {
  std::size_t calls = 0, bytes = 0;
  friend bool operator==(const Allocations&, const Allocations&) = default;
};
thread_local Allocations* active;
} // namespace

void* operator new(std::size_t bytes) {
  void* p = std::malloc(bytes ? bytes : 1);
  if (!p) throw std::bad_alloc{};
  if (active) {
    ++active->calls;
    active->bytes += bytes;
  }
  return p;
}
void* operator new[](std::size_t bytes) { return ::operator new(bytes); }
void operator delete(void* p) noexcept { std::free(p); }
void operator delete[](void* p) noexcept { std::free(p); }
void operator delete(void* p, std::size_t) noexcept { std::free(p); }
void operator delete[](void* p, std::size_t) noexcept { std::free(p); }

namespace {
using namespace cgpui;
constexpr std::size_t warmup = 120, samples = 2400;
using Times = std::array<std::int64_t, samples>;

class Scene final : public View {
 public:
  AnyElement render(ViewContext&) override { return {}; }
  void paint(PaintList&, Size) override {}
  EventResult handle_event(const PlatformEvent&, const ViewContext&) override {
    return EventResult::consumed_event();
  }
};

class Node final : public Element {
 public:
  bool focusable() const override { return true; }
};

struct Run {
  TestApp app;
  TestAppWindow window = app.open_window({}, std::make_unique<Scene>());
  std::unique_ptr<FrameObserver> observer;
  std::shared_ptr<const DispatchTrace> trace;
  Allocations allocations;
  Times times{};
  bool delivered = false;

  void prepare(std::size_t depth, int mode) {
    window.draw_frame();
    if (mode) observer = std::make_unique<FrameObserver>(app);
    if (mode == 2) observer->set_dispatch_limit(32);
    window.window().with_context([&](const ViewContext& cx) {
      auto tree = std::make_unique<ElementTree>();
      auto leaf = tree->set_root(std::make_unique<Node>());
      for (std::size_t i = 1; i < depth; ++i) leaf = tree->append_child(leaf, std::make_unique<Node>());
      cx.set_element_tree(std::move(tree));
      cx.request_keyboard_focus(leaf);
      cx.runtime.set_after_event_callback([this, depth, leaf](const ViewContext& context,
                                                             const EventDispatchRecord& event) {
        delivered = event.route.target_element_id == leaf && event.route.element_ancestry.size() == depth &&
                    event.result.consumed && !event.result.cancelled;
        if (observer) trace = observer->dispatch_trace(context);
      });
    });
  }

  std::int64_t key() {
    using namespace std::chrono;
    trace.reset();
    delivered = false;
    allocations = {};
    active = &allocations;
    const auto begin = steady_clock::now();
    window.dispatch_keystroke(KeyboardKey{.key_code = 65});
    const auto elapsed = steady_clock::now() - begin;
    active = nullptr;
    return duration_cast<nanoseconds>(elapsed).count();
  }
};

void report(const char* name, Times& times) {
  std::ranges::sort(times);
  std::cout << ' ' << name << "_p50_ns=" << times[samples / 2 - 1]
            << ' ' << name << "_p95_ns=" << times[samples * 95 / 100 - 1];
}

bool measure(std::size_t depth) {
  Run runs[3]; // no observer, attached but off, enabled
  for (int i = 0; i < 3; ++i) runs[i].prepare(depth, i);
  Times deltas{};
  for (std::size_t i = 0; i < samples + warmup; ++i) {
    for (int j = 0; j < 3; ++j) {
      auto& run = runs[(i + j) % 3];
      const auto duration = run.key();
      if (!run.delivered) return false;
      if (i >= warmup) run.times[i - warmup] = duration;
    }
    const auto& trace = runs[2].trace;
    if (runs[0].trace || runs[1].trace || !trace || trace->truncated ||
        trace->steps.size() != depth + 1 || trace->steps.front().stage != DispatchStage::target ||
        trace->steps.back().stage != DispatchStage::view || !trace->steps.back().result.consumed ||
        !trace->steps.back().elapsed_ns) return false;
    if (i < warmup) continue;
    if (runs[0].allocations != runs[1].allocations) return false;
    deltas[i - warmup] = runs[2].times[i - warmup] - runs[1].times[i - warmup];
  }
  std::cout << "depth=" << depth << " samples=" << samples << " warmup=" << warmup;
  const char* names[] = {"bare", "off", "on"};
  for (int i = 0; i < 3; ++i) {
    report(names[i], runs[i].times);
    std::cout << ' ' << names[i] << "_last_calls_bytes=" << runs[i].allocations.calls
              << '/' << runs[i].allocations.bytes;
  }
  report("paired_on_minus_off", deltas);
  std::cout << '\n';
  return true;
}
} // namespace

int main() {
  return measure(1) && measure(16) ? 0 : 1;
}
