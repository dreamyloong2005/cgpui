#pragma once

#include <cstdint>
#include <iosfwd>
#include <optional>
#include <string_view>

namespace lab::scene3d::probe {

struct Rollup {
  std::uint64_t rss_bytes;
  std::uint64_t rss_anon_bytes;
};

std::optional<Rollup> parse_smaps_rollup(std::string_view text);

// Opt-in, process-wide allocator experiment, separate from GPU retirement.
class HeapProbe {
 public:
  static bool supported();
  bool drained(std::ostream& out, unsigned cycle) const;
  bool closed(std::ostream& out, unsigned cycle) const;
  bool idle_trim(std::ostream& out, unsigned cycle);

 private:
  bool trimmed_ = false;
};

} // namespace lab::scene3d::probe
