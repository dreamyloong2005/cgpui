#include "paint_reservation_internal.hpp"
#include "cgpui/ui/paint.hpp"

#include <algorithm>
#include <cstdlib>
#include <iostream>
#include <new>
#include <unordered_map>
#include <utility>

namespace {
// Count ordinary requests over one fresh PaintList's lifetime. Suspend the
// hook during bookkeeping, including STL debug iterator allocations.
struct Meter {
  std::unordered_map<void*, std::size_t> blocks;
  std::size_t calls = 0, bytes = 0, live = 0, peak = 0;
};
thread_local Meter* active = nullptr;
struct Scope {
  Meter* previous;
  explicit Scope(Meter* meter) : previous(std::exchange(active, meter)) {}
  ~Scope() { active = previous; }
};
} // namespace

void* operator new(std::size_t bytes) {
  auto* ptr = std::malloc(bytes ? bytes : 1);
  if (!ptr) throw std::bad_alloc{};
  if (auto* meter = active) {
    Scope pause(nullptr);
    try {
      if (!meter->blocks.emplace(ptr, bytes).second) std::abort();
    } catch (...) {
      std::free(ptr);
      throw;
    }
    ++meter->calls;
    meter->bytes += bytes;
    meter->live += bytes;
    meter->peak = std::max(meter->peak, meter->live);
  }
  return ptr;
}
void* operator new[](std::size_t bytes) { return ::operator new(bytes); }
void operator delete(void* ptr) noexcept {
  if (auto* meter = active) {
    Scope pause(nullptr);
    const auto it = meter->blocks.find(ptr);
    if (it != meter->blocks.end()) {
      meter->live -= it->second;
      meter->blocks.erase(it);
    }
  }
  std::free(ptr);
}
void operator delete[](void* ptr) noexcept { ::operator delete(ptr); }
void operator delete(void* ptr, std::size_t) noexcept { ::operator delete(ptr); }
void operator delete[](void* ptr, std::size_t) noexcept { ::operator delete(ptr); }

namespace {
using namespace cgpui;
constexpr WindowRuntimeId root{1}, child{2};
constexpr auto limit = (2U * 1024 * 1024) / sizeof(PaintCommand);
constexpr auto large = std::min<std::size_t>(1001, limit);

struct Step {
  WindowRuntimeId window;
  const char* phase;
  std::size_t count, hint;
};

struct Sample {
  std::size_t initial = 0, capacity = 0, calls = 0, bytes = 0, peak = 0, live = 0, destroyed = 0;
  bool operator==(const Sample&) const = default;
};

bool measure(Step step, std::size_t hint, Sample& sample) {
  Meter meter;
  const bool mixed = step.window == child;
  {
    Scope recording(&meter);
    PaintList list;
    if (hint && !RuntimePaintReservation::apply(list, hint)) return false;
    sample.initial = RuntimePaintReservation::capacity(list);
    if (sample.initial < hint) return false;
    for (std::size_t i = 0; i < step.count; ++i) {
      const Rect rect{{float(i), mixed ? 2.F : 1.F}, {8, 6}};
      const Color color{float(i % 4) / 4, .25F, .75F, .5F};
      if (mixed && i % 2) list.fill_rounded_rect(rect, color, BorderRadii::all(2));
      else list.fill_rect(rect, color);
    }
    sample.capacity = RuntimePaintReservation::capacity(list);
    sample.live = meter.live;
    if (list.commands().size() != step.count || sample.capacity < step.count ||
        sample.live < sample.capacity * sizeof(PaintCommand)) return false;
    // Check every item after the last possible reallocation, outside the meter.
    Scope pause(nullptr);
    for (std::size_t i = 0; i < step.count; ++i) {
      const auto& command = list.commands()[i];
      const bool rounded = mixed && i % 2;
      if (command.kind != (rounded ? PaintCommandKind::rounded_rect : PaintCommandKind::solid_rect))
        return false;
      const auto& rect = rounded ? command.rounded_rect.rect : command.solid_rect.rect;
      const auto& color = rounded ? command.rounded_rect.color : command.solid_rect.color;
      if (rect.origin.x != float(i) || rect.origin.y != (mixed ? 2.F : 1.F) ||
          rect.size.width != 8 || rect.size.height != 6 || color.r != float(i % 4) / 4 ||
          color.g != .25F || color.b != .75F || color.a != .5F ||
          (rounded && command.rounded_rect.radius.top_left != 2)) return false;
    }
  }
  sample.calls = meter.calls;
  sample.bytes = meter.bytes;
  sample.peak = meter.peak;
  sample.destroyed = meter.live;
  if (sample.destroyed || !meter.blocks.empty() || sample.peak < sample.live ||
      sample.bytes < sample.peak) return false;
  // A hint bounds the first reserve, not the frame's memory. During growth
  // both the old and new command buffers must be visible in the high-water mark.
  return sample.initial == sample.capacity ||
         sample.peak >= (sample.initial + sample.capacity) * sizeof(PaintCommand);
}

void print(const char* tag, const Sample& sample) {
  std::cout << ' ' << tag << "_initial=" << sample.initial << ' ' << tag << "_capacity=" << sample.capacity
            << ' ' << tag << "_calls=" << sample.calls << ' ' << tag << "_bytes=" << sample.bytes
            << ' ' << tag << "_peak=" << sample.peak << ' ' << tag << "_live=" << sample.live
            << ' ' << tag << "_destroyed=" << sample.destroyed;
}
} // namespace

int main() {
  RuntimePaintReservation hints;
  hints.set_budget(~std::size_t{0});
  constexpr Step steps[]{
      {root, "cold", large, 0}, {child, "cold", 7, 0},
      {root, "steady", large, large}, {child, "steady", 7, 7},
      {root, "drop", 7, large}, {child, "rise", large, 7},
      {root, "settled", 7, 7}, {child, "drop", 7, large},
      {root, "rise", large, 7}, {child, "rebound", large, 7},
      {root, "empty", 0, large}, {child, "over", limit + 1, large},
      {root, "after_empty", large, 0}, {child, "capped", limit + 1, limit},
      {child, "capped_drop", 7, limit}};
  for (const auto step : steps) {
    const auto ticket = hints.begin(step.window);
    if (ticket.window != step.window || ticket.commands != step.hint) return 1;
    Sample fresh, reserved;
    if (!measure(step, 0, fresh) || !measure(step, ticket.commands, reserved)) return 2;
    std::cout << "PAINT_PEAK window=" << step.window.value << " phase=" << step.phase
              << " commands=" << step.count << " hint=" << ticket.commands;
    print("fresh", fresh);
    print("reserved", reserved);
    std::cout << '\n';
    if (!step.hint && fresh != reserved) return 3;
    if (step.hint == large && step.count == large && reserved.peak >= fresh.peak) return 4;
    if (step.hint >= large && step.count <= 7 && reserved.peak <= fresh.peak) return 5;
    hints.publish(ticket, step.count);
  }
}
