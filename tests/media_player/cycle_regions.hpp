#pragma once

#include <array>
#include <cstdint>
#include <iostream>
#include <utility>
#include <windows.h>

namespace cycle_regions {

// Handles are opaque. Numeric overlap with a committed range is evidence
// of that overlap only, never of ownership of the whole allocation. Other
// heap segments, stacks and independent reservations can all be unknown.
struct HeapHandles {
  HANDLE primary = GetProcessHeap();
  std::array<HANDLE, 128> handles{};
  DWORD count = GetProcessHeaps(static_cast<DWORD>(handles.size()), handles.data());

  bool complete() const { return count && count <= handles.size(); }
};

struct Allocation {
  std::size_t committed = 0, reserved = 0, largest = 0;
  std::size_t commits = 0, reserves = 0;
  bool primary = false, other = false;

  void commit(std::uintptr_t begin, std::size_t size, const HeapHandles& heaps) {
    ++commits;
    committed += size;
    if (size > largest) largest = size;
    const auto overlaps = [&](HANDLE handle) {
      const auto value = reinterpret_cast<std::uintptr_t>(handle);
      return value >= begin && value - begin < size;
    };
    if (overlaps(heaps.primary)) primary = true;
    if (!heaps.complete() || other) return;
    for (DWORD i = 0; i < heaps.count; ++i)
      if (heaps.handles[i] != heaps.primary && overlaps(heaps.handles[i])) other = true;
  }

  const char* match() const {
    if (primary == other) return "unknown";
    return primary ? "default_handle" : "other_handle";
  }
};

struct Summary {
  std::size_t bases = 0, committed = 0, reserved = 0, commits = 0, reserves = 0;
  std::size_t primary = 0, other = 0;
  Allocation largest_run;
  std::array<Allocation, 4> top{};

  void add(Allocation a) {
    if (!a.commits && !a.reserves) return;
    ++bases;
    committed += a.committed;
    reserved += a.reserved;
    commits += a.commits;
    reserves += a.reserves;
    if (a.primary && !a.other) primary += a.committed;
    if (a.other && !a.primary) other += a.committed;
    if (a.largest > largest_run.largest) largest_run = a;
    for (auto& slot : top)
      if (a.committed > slot.committed) std::swap(slot, a);
  }

  // Adjacent runs with the same AllocationBase form a reservation. The
  // walk is not atomic and does not include mapped or image-backed pages.
  bool collect(const HeapHandles& heaps) {
    SYSTEM_INFO system{};
    GetSystemInfo(&system);
    auto at = reinterpret_cast<std::uintptr_t>(system.lpMinimumApplicationAddress);
    const auto last = reinterpret_cast<std::uintptr_t>(system.lpMaximumApplicationAddress);
    void* base = nullptr;
    Allocation current;
    while (at <= last) {
      MEMORY_BASIC_INFORMATION region{};
      if (VirtualQuery(reinterpret_cast<const void*>(at), &region, sizeof(region)) != sizeof(region) ||
          reinterpret_cast<std::uintptr_t>(region.BaseAddress) != at || !region.RegionSize) return false;
      const bool included = (region.State == MEM_COMMIT || region.State == MEM_RESERVE) &&
                            region.Type == MEM_PRIVATE;
      if (included && !region.AllocationBase) return false;
      const auto next = included ? region.AllocationBase : nullptr;
      if (base != next) {
        add(current);
        current = {};
        base = next;
      }
      if (included && region.State == MEM_COMMIT) current.commit(at, region.RegionSize, heaps);
      if (included && region.State == MEM_RESERVE) {
        current.reserved += region.RegionSize;
        ++current.reserves;
      }
      if (region.RegionSize > last - at) break;
      at += region.RegionSize;
    }
    add(current);
    return true;
  }
};

inline bool report(int joined, int idle_ms, bool trimmed) {
  const HeapHandles heaps;
  Summary data;
  const bool complete = data.collect(heaps);
  const auto prefix = [&] {
    std::cout << "media.regions joined=" << joined << " idle_ms=" << idle_ms << " after_trim=" << trimmed;
  };
  prefix();
  if (!complete) {
    std::cout << " scan=incomplete\n";
    return false;
  }
  std::cout << " scan=complete heaps=" << heaps.count << " heap_list_complete=" << heaps.complete()
            << " bases=" << data.bases << " committed=" << data.committed << " reserved=" << data.reserved
            << " commit_runs=" << data.commits << " reserve_runs=" << data.reserves
            << " default_handle_commit=" << data.primary << " other_handle_commit=" << data.other
            << " unknown_commit=" << data.committed - data.primary - data.other
            << " max_commit_run=" << data.largest_run.largest << " max_run_match=" << data.largest_run.match() << '\n';
  for (std::size_t i = 0; i < data.top.size() && data.top[i].committed; ++i) {
    const auto& a = data.top[i];
    prefix();
    std::cout << " commit_rank=" << i + 1 << " heap_match=" << a.match()
              << " committed=" << a.committed << " reserved=" << a.reserved
              << " commit_runs=" << a.commits << " reserve_runs=" << a.reserves
              << " max_commit_run=" << a.largest << '\n';
  }
  return true;
}

} // namespace cycle_regions
