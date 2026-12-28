#include "rect_snapshot.hpp"
#include "rect_writer.hpp"
#include "../../../src/ui/paint_reservation_internal.hpp"

#include <cstdlib>
#include <iostream>
#include <new>

namespace {
struct Requests {
  std::size_t calls = 0, bytes = 0, fail_at = 0;
};
thread_local Requests* active = nullptr;

auto measure(Requests& requests, auto operation) {
  struct Reset { ~Reset() { active = nullptr; } } reset;
  active = &requests;
  return operation();
}
} // namespace

void* operator new(std::size_t bytes) {
  if (active) {
    if (++active->calls == active->fail_at) throw std::bad_alloc{};
    active->bytes += bytes;
  }
  if (auto* ptr = std::malloc(bytes ? bytes : 1)) return ptr;
  throw std::bad_alloc{};
}
void* operator new[](std::size_t bytes) { return ::operator new(bytes); }
void operator delete(void* ptr) noexcept { std::free(ptr); }
void operator delete[](void* ptr) noexcept { std::free(ptr); }
void operator delete(void* ptr, std::size_t) noexcept { std::free(ptr); }
void operator delete[](void* ptr, std::size_t) noexcept { std::free(ptr); }

namespace {
using namespace cgpui;
using namespace lab::paint_stream;

bool failures(auto operation, std::size_t calls) {
  for (std::size_t n = 1; n <= calls; ++n) {
    Requests failed{.fail_at = n};
    if (measure(failed, operation) || failed.calls != n) return false;
  }
  return operation().has_value();
}

bool trial(std::size_t count, bool mixed, bool stacked) {
  const auto paint = [=](auto& list) {
    if (stacked) {
      list.push_clip({{0, 0}, {99, 33}});
      list.push_metadata({.opacity = .75F});
    }
    for (std::size_t i = 0; i < count; ++i) {
      const Rect rect{{float(i), 0}, {8, 8}};
      if (mixed && i % 2) list.fill_rounded_rect(rect, {}, BorderRadii::all(2));
      else list.fill_rect(rect, {});
    }
  };
  const auto rounded = mixed ? count / 2 : 0;
  const auto budget = count * sizeof(PaintCommand);
  const auto build = [&](bool reserve) {
    PaintList list;
    if (reserve && !RuntimePaintReservation::apply(list, count)) return false;
    paint(list);
    return list.commands().size() == count;
  };
  const auto direct = [&] { return RectWriter::record(budget, paint); };
  const auto hinted = [&] { return RectWriter::record(budget, paint, {count - rounded, rounded}); };
  Requests fresh, reserved, write, exact, read;
  if (!measure(fresh, [&] { return build(false); }) ||
      !measure(reserved, [&] { return build(true); })) return false;
  const auto a = measure(write, direct);
  const auto b = measure(exact, hinted);
  if (!a || !b || a->size() != count || b->size() != count || a->inline_bytes() != b->inline_bytes() ||
      a->inline_bytes() >= budget || write.bytes < a->inline_bytes() || exact.bytes < b->inline_bytes()) return false;
  const auto snapshot = [&] { return read_rect_commands(*b, budget); };
  const auto commands = measure(read, snapshot);
  if (!commands || commands->size() != count || read.bytes < budget) return false;
  for (std::size_t i = 0; i < count; ++i) {
    const auto& c = (*commands)[i];
    if (c.kind != (mixed && i % 2 ? PaintCommandKind::rounded_rect : PaintCommandKind::solid_rect) ||
        c.solid_rect.rect.origin.x != float(i) || c.clip_rect.has_value() != stacked ||
        c.metadata.opacity != (stacked ? .75F : 1.F)) return false;
  }
  if (stacked) {
    if (!failures(direct, write.calls) || !failures(hinted, exact.calls) ||
        !failures(snapshot, read.calls)) return false;
    // Simulate a callback swallowing exceptions during growth. Publication
    // must fail even when the order entry has already been appended.
    const auto caught = [&] {
      return RectWriter::record(budget, [&](auto& list) {
        try { paint(list); } catch (const std::bad_alloc&) {}
      });
    };
    if (!failures(caught, write.calls)) return false;
  }
  std::cout << "RECT_WRITE commands=" << count << " rounded=" << rounded << " stacked=" << stacked
            << " inline=" << a->inline_bytes() << " fresh_calls=" << fresh.calls << " fresh_bytes=" << fresh.bytes
            << " reserve_calls=" << reserved.calls << " reserve_bytes=" << reserved.bytes
            << " write_calls=" << write.calls << " write_bytes=" << write.bytes
            << " exact_calls=" << exact.calls << " exact_bytes=" << exact.bytes
            << " read_calls=" << read.calls << " read_bytes=" << read.bytes << '\n';
  return true;
}
} // namespace

int main() {
  if (!trial(1001, false, false)) return 1;
  if (!trial(1001, true, false)) return 2;
  if (!trial(7, true, true)) return 3;
}
