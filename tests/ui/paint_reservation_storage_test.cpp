#include "paint_reservation_internal.hpp"
#include "cgpui/ui/paint.hpp"

#include <cstdlib>
#include <iostream>
#include <new>

namespace {
struct Requests {
  std::size_t calls = 0, bytes = 0;
  bool fail_next = false;
};
thread_local Requests* active = nullptr;
struct Count {
  explicit Count(Requests& requests) { active = &requests; }
  ~Count() { active = nullptr; }
};
} // namespace

void* operator new(std::size_t bytes) {
  if (active) {
    ++active->calls;
    active->bytes += bytes;
    if (active->fail_next) {
      active->fail_next = false;
      throw std::bad_alloc{};
    }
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
constexpr std::size_t commands = 1001;
constexpr auto limit = (2U * 1024 * 1024) / sizeof(PaintCommand);

void append(PaintList& list, std::size_t n) {
  for (std::size_t i = 0; i < n; ++i) {
    list.fill_rect({{float(i % 40), float(i / 40)}, {10, 8}},
                   {float(i % 4) / 4, .25F, .75F, .5F});
  }
}

bool identical(const PaintList& a, const PaintList& b, std::size_t n) {
  if (a.commands().size() < n || b.commands().size() != n) return false;
  for (std::size_t i = 0; i < n; ++i) {
    const auto& x = a.commands()[i];
    const auto& y = b.commands()[i];
    const auto& l = x.solid_rect;
    const auto& r = y.solid_rect;
    if (x.kind != PaintCommandKind::solid_rect || x.kind != y.kind ||
        l.rect.origin.x != r.rect.origin.x || l.rect.origin.y != r.rect.origin.y ||
        l.rect.size.width != r.rect.size.width || l.rect.size.height != r.rect.size.height ||
        l.color.r != r.color.r || l.color.g != r.color.g || l.color.b != r.color.b ||
        l.color.a != r.color.a || l.clip_rect || r.clip_rect || x.clip_rect || y.clip_rect ||
        l.clip_stack != r.clip_stack || l.composition_stack != r.composition_stack ||
        l.metadata != r.metadata || x.clip_stack != y.clip_stack ||
        x.composition_stack != y.composition_stack || x.metadata != y.metadata) return false;
  }
  return true;
}

bool rejected(const PaintList& reference) {
  PaintList list;
  Requests invalid;
  {
    Count count(invalid);
    if (RuntimePaintReservation::apply(list, 0) ||
        RuntimePaintReservation::apply(list, limit + 1) ||
        RuntimePaintReservation::apply(list, ~std::size_t{0})) return false;
  }
  if (invalid.calls || !list.commands().empty()) return false;
  RuntimePaintReservation history;
  Requests setup{.fail_next = true};
  { Count count(setup); history.set_budget(commands * sizeof(PaintCommand)); }
  if (setup.fail_next || history.begin({1}).window.value) return false;
  Requests fault{.fail_next = true};
  {
    Count count(fault);
    if (RuntimePaintReservation::apply(list, commands)) return false;
  }
  if (fault.fail_next || !list.commands().empty()) return false;
  append(list, 7);
  const auto before = list.commands();
  {
    Count count(invalid);
    if (RuntimePaintReservation::apply(list, commands)) return false;
  }
  return !invalid.calls && list.commands().data() == before.data() && identical(reference, list, 7);
}
} // namespace

int main() {
  using namespace cgpui;
  // Count only ordinary C++ requests during reserve and append, not frame lifetime.
  PaintList fresh, reserved;
  Requests cold, hinted;
  {
    Count count(cold);
    append(fresh, commands);
  }
  {
    Count count(hinted);
    if (!RuntimePaintReservation::apply(reserved, commands)) return 1;
    append(reserved, commands);
  }
  std::cout << "PAINT_RESERVATION commands=" << commands << " fresh_calls=" << cold.calls
            << " fresh_bytes=" << cold.bytes << " reserved_calls=" << hinted.calls
            << " reserved_bytes=" << hinted.bytes << '\n';
  if (fresh.commands().size() != commands || !identical(fresh, reserved, commands) ||
      !hinted.calls || hinted.calls >= cold.calls || hinted.bytes >= cold.bytes) return 2;
  if (!rejected(fresh)) return 3;

  // A smaller next hint pays for its own fresh list, not the old high-water mark.
  PaintList small;
  Requests reduced;
  {
    Count count(reduced);
    if (!RuntimePaintReservation::apply(small, 7)) return 4;
    append(small, 7);
  }
  return reduced.bytes && reduced.bytes < hinted.bytes && identical(fresh, small, 7) ? 0 : 5;
}
