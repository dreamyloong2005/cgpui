#pragma once

#if defined(_WIN32) && defined(_M_X64)
#include <array>
#include <cstddef>
#include <cstdint>
#include <cstdio>
#include <windows.h>
#include <psapi.h>

namespace cycle_allocations::detail {

constexpr std::size_t threshold = 128 * 1024;

struct Trace {
  std::array<std::uint32_t, 24> rvas{};
  std::size_t count = 0;
  bool truncated = false;
  bool operator==(const Trace&) const = default;
};

struct Image {
  std::uintptr_t base = 0;
  DWORD size = 0;

  bool identify() noexcept {
    MODULEINFO module{};
    if (!GetModuleInformation(GetCurrentProcess(), GetModuleHandleW(nullptr), &module, sizeof(module)))
      return false;
    base = reinterpret_cast<std::uintptr_t>(module.lpBaseOfDll);
    size = module.SizeOfImage;
    return base && size;
  }

  __declspec(noinline) Trace capture() const noexcept {
    Trace result;
    void* frames[48]{};
    // Discard the capture helper. Only EXE-relative return PCs survive.
    const auto n = CaptureStackBackTrace(1, 48, frames, nullptr);
    result.truncated = n == 48; // Conservatively flag even an exact fit.
    for (USHORT i = 0; i < n; ++i) {
      const auto pc = reinterpret_cast<std::uintptr_t>(frames[i]);
      if (pc < base || pc - base >= size) continue;
      if (result.count == result.rvas.size()) {
        result.truncated = true;
        break;
      }
      result.rvas[result.count++] = static_cast<std::uint32_t>(pc - base);
    }
    return result;
  }
};

struct Counts {
  std::size_t allocations = 0, frees = 0, bytes = 0, live_bytes = 0, peak_bytes = 0, peak_count = 0;

  std::size_t live() const noexcept { return allocations - frees; }

  void add(std::size_t amount) noexcept {
    ++allocations;
    bytes += amount;
    live_bytes += amount;
    if (live_bytes > peak_bytes) peak_bytes = live_bytes;
    if (live() > peak_count) peak_count = live();
  }

  void remove(std::size_t amount) noexcept {
    ++frees;
    live_bytes -= amount;
  }

  void print() const {
    std::printf(" allocations=%zu frees=%zu bytes=%zu live=%zu live_bytes=%zu peak_bytes=%zu peak_count=%zu",
                allocations, frees, bytes, live(), live_bytes, peak_bytes, peak_count);
  }
};

struct Summary {
  Counts total;
  std::size_t groups = 0, overflow = 0, truncated = 0, missing = 0, reentrant = 0;

  bool complete() const noexcept { return !overflow && !truncated && !missing && !reentrant; }

  void print() const {
    total.print();
    std::printf(" groups=%zu overflow=%zu truncated=%zu missing=%zu reentrant=%zu complete=%d\n",
                groups, overflow, truncated, missing, reentrant, complete());
  }
};

struct Table {
  struct Entry { void* pointer; std::size_t bytes, group; };
  struct Group { Trace trace; Counts counts; };
  std::array<Entry, 256> entries{};
  std::array<Group, 64> groups{};
  Summary summary;

  void add(void* pointer, std::size_t bytes, const Trace& trace) noexcept {
    auto& s = summary;
    std::size_t index = 0;
    while (index < s.groups && groups[index].trace != trace) ++index;
    if (index == groups.size() || s.total.live() == entries.size()) {
      ++s.overflow;
      return;
    }
    if (index == s.groups) groups[s.groups++] = {trace, {}};
    entries[s.total.live()] = {pointer, bytes, index};
    s.total.add(bytes);
    groups[index].counts.add(bytes);
  }

  // Ordinary unsized deletes can also refer to pre-start or small blocks.
  // Retain a pointer only while its allocation remains live; never print it.
  void remove(void* pointer) noexcept {
    auto& total = summary.total;
    for (std::size_t i = 0; i < total.live(); ++i) {
      const auto item = entries[i];
      if (item.pointer != pointer) continue;
      groups[item.group].counts.remove(item.bytes);
      total.remove(item.bytes);
      entries[i] = entries[total.live()];
      entries[total.live()] = {};
      return;
    }
  }
};

} // namespace cycle_allocations::detail
#endif
