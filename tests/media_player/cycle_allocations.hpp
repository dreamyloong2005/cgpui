#pragma once

// Include in one translation unit of the dedicated diagnostic EXE only.
// Ordinary C++ requests, not aligned new, direct malloc, DLL heaps or commit.
#if defined(_WIN32) && defined(_M_X64)
#include "cycle_allocation_table.hpp"

#include <atomic>
#include <cstdlib>
#include <new>

namespace cycle_allocations {
namespace detail {

inline constinit Table table{};
inline constinit Image image{};
inline constinit std::atomic<bool> active{false};
inline constinit bool stacks = false;
inline thread_local bool capturing = false;
inline SRWLOCK gate = SRWLOCK_INIT;

struct Lock {
  Lock() noexcept { AcquireSRWLockExclusive(&gate); }
  ~Lock() { ReleaseSRWLockExclusive(&gate); }
  Lock(const Lock&) = delete;
  Lock& operator=(const Lock&) = delete;
};

inline void record(void* pointer, std::size_t bytes) noexcept {
  if (bytes < threshold || !active.load(std::memory_order_acquire)) return;
  Trace trace;
  if (stacks) {
    if (capturing) {
      Lock lock;
      if (active.load(std::memory_order_relaxed)) ++table.summary.reentrant;
      return;
    }
    capturing = true;
    trace = image.capture();
    capturing = false;
  }
  Lock lock;
  if (!active.load(std::memory_order_relaxed)) return;
  if (stacks && !trace.count) ++table.summary.missing;
  if (trace.truncated) ++table.summary.truncated;
  table.add(pointer, bytes, trace);
}

inline void release(void* pointer) noexcept {
  if (!pointer) return;
  if (active.load(std::memory_order_acquire)) {
    Lock lock;
    if (active.load(std::memory_order_relaxed)) table.remove(pointer);
  }
  std::free(pointer);
}

} // namespace detail

// The owning thread starts before launching workers and finishes after
// joining them. Each checkpoint is a snapshot, not a stop/reset boundary.
inline bool start(bool collect_stacks) {
  using namespace detail;
  if (active.load() || table.summary.total.live()) return false;
  if (collect_stacks && (!image.identify() || !image.capture().count)) return false;
  stacks = collect_stacks;
  table.summary = {};
  std::printf("media.alloc start=1 stacks=%d threshold=%zu\n", stacks, threshold);
  active.store(true, std::memory_order_release);
  return true;
}

inline bool checkpoint(int iteration, std::size_t expected_live = 0) {
  using namespace detail;
  if (!active.load()) return false;
  Summary snapshot;
  {
    Lock lock;
    snapshot = table.summary;
  }
  std::printf("media.alloc iteration=%d expected_live=%zu", iteration, expected_live);
  snapshot.print();
  return snapshot.complete() && snapshot.total.live() == expected_live;
}

inline bool finish() {
  using namespace detail;
  {
    Lock lock;
    if (!active.exchange(false)) return false;
  }
  const auto& s = table.summary;
  if (stacks) {
    for (std::size_t i = 0; i < s.groups; ++i) {
      const auto& group = table.groups[i];
      std::printf("media.alloc_stack id=%zu", i);
      group.counts.print();
      std::printf(" truncated=%d exe_rvas=", group.trace.truncated);
      for (std::size_t j = 0; j < group.trace.count; ++j)
        std::printf("%s%08x", j ? "," : "", static_cast<unsigned>(group.trace.rvas[j]));
      std::putchar('\n');
    }
  }
  std::printf("media.alloc finish=1 stacks=%d", stacks);
  s.print();
  return s.complete() && s.total.allocations && !s.total.live() && !s.total.live_bytes;
}

} // namespace cycle_allocations

void* operator new(std::size_t bytes) {
  for (;;) {
    if (void* pointer = std::malloc(bytes ? bytes : 1)) {
      cycle_allocations::detail::record(pointer, bytes);
      return pointer;
    }
    const auto handler = std::get_new_handler();
    if (!handler) throw std::bad_alloc{};
    handler();
  }
}

void* operator new[](std::size_t bytes) { return ::operator new(bytes); }
void operator delete(void* p) noexcept { cycle_allocations::detail::release(p); }
void operator delete[](void* p) noexcept { cycle_allocations::detail::release(p); }
void operator delete(void* p, std::size_t) noexcept { cycle_allocations::detail::release(p); }
void operator delete[](void* p, std::size_t) noexcept { cycle_allocations::detail::release(p); }
#endif
