#include "heap_probe.hpp"

#include <charconv>
#include <limits>
#include <ostream>

#if defined(__linux__) && defined(__GLIBC_PREREQ)
#if __GLIBC_PREREQ(2, 33)
#define SCENE_HAS_MALLINFO2
#include <cerrno>
#include <fcntl.h>
#include <malloc.h>
#include <unistd.h>
#endif
#endif

namespace lab::scene3d::probe {
namespace {

bool parse_kib(std::string_view field, std::optional<std::uint64_t>& bytes) {
  if (bytes) return false;
  const auto begin = field.find_first_not_of(" \t");
  if (begin == field.npos) return false;
  std::uint64_t kib;
  const auto end = field.data() + field.size();
  const auto [ptr, ec] = std::from_chars(field.data() + begin, end, kib);
  if (ec != std::errc{} || kib > std::numeric_limits<std::uint64_t>::max() / 1024) return false;
  const std::string_view rest(ptr, end);
  const auto unit = rest.find_first_not_of(" \t");
  if (!unit || unit == rest.npos || rest.substr(unit) != "kB") return false;
  bytes = kib * 1024;
  return true;
}

#ifdef SCENE_HAS_MALLINFO2
struct Snapshot {
  Rollup rollup;
  struct mallinfo2 heap;
};

// Keep allocator-backed streams out of the before/after interval. Reject a
// truncated rollup rather than silently substituting a zero or a partial RSS.
std::optional<Snapshot> snapshot() {
  const int fd = open("/proc/self/smaps_rollup", O_RDONLY | O_CLOEXEC);
  if (fd < 0) return {};
  char buffer[4096];
  std::size_t size = 0;
  while (size < sizeof(buffer)) {
    const auto count = read(fd, buffer + size, sizeof(buffer) - size);
    if (count == 0) break;
    if (count < 0) {
      if (errno == EINTR) continue;
      close(fd);
      return {};
    }
    size += static_cast<std::size_t>(count);
  }
  if (close(fd) || size == sizeof(buffer)) return {};
  const auto rollup = parse_smaps_rollup({buffer, size});
  if (!rollup) return {};
  return Snapshot{*rollup, mallinfo2()};
}

std::ostream& report(std::ostream& out, std::string_view stage, unsigned cycle, const Snapshot& sample) {
  const auto& [rss, heap] = sample;
  return out << "scene3d.heap stage=" << stage << " cycle=" << cycle
             << " rss_bytes=" << rss.rss_bytes << " rss_anon_bytes=" << rss.rss_anon_bytes
             << " arena_bytes=" << heap.arena << " uordblks_bytes=" << heap.uordblks
             << " fordblks_bytes=" << heap.fordblks << " hblkhd_bytes=" << heap.hblkhd;
}
#endif
} // namespace

std::optional<Rollup> parse_smaps_rollup(std::string_view text) {
  std::optional<std::uint64_t> rss, anon;
  while (!text.empty()) {
    const auto newline = text.find('\n');
    if (newline == text.npos) return {};
    const auto line = text.substr(0, newline);
    if (line.starts_with("Rss:") && !parse_kib(line.substr(4), rss)) return {};
    if (line.starts_with("Anonymous:") && !parse_kib(line.substr(10), anon)) return {};
    text.remove_prefix(newline + 1);
  }
  if (!rss || !anon || *anon > *rss) return {};
  return Rollup{*rss, *anon};
}

bool HeapProbe::supported() {
#ifdef SCENE_HAS_MALLINFO2
  return true;
#else
  return false;
#endif
}

bool HeapProbe::drained(std::ostream& out, unsigned cycle) const {
#ifdef SCENE_HAS_MALLINFO2
  if (trimmed_) return false;
  if (const auto sample = snapshot()) return bool(report(out, "drained", cycle, *sample) << '\n');
#endif
  return false;
}

bool HeapProbe::closed(std::ostream& out, unsigned cycle) const {
#ifdef SCENE_HAS_MALLINFO2
  if (trimmed_) return false;
  if (const auto sample = snapshot()) return bool(report(out, "closed", cycle, *sample) << '\n');
#endif
  return false;
}

bool HeapProbe::idle_trim(std::ostream& out, unsigned cycle) {
#ifdef SCENE_HAS_MALLINFO2
  if (trimmed_ || !out) return false;
  const auto before = snapshot();
  if (!before) return false;
  trimmed_ = true;
  const int result = malloc_trim(0); // Zero means no memory released, not an error.
  const auto after = snapshot();
  if (!after) return false;
  report(out, "before_trim", cycle, *before) << '\n';
  return bool(report(out, "after_trim", cycle, *after) << " trim_result=" << result << '\n');
#else
  return false;
#endif
}

} // namespace lab::scene3d::probe
