#pragma once

#include "../support/native_plot_transfer.hpp"

#include <string_view>

namespace charts_transfer {

constexpr std::size_t initial = 1'000'000, batch = 4096, warmup = 5, rounds = 30;
constexpr cgpui::charts::Range history{125'000, 374'999};

struct Workload {
  std::string_view name;
  bool frozen;
  bool append;
  bool replay;
  bool rebuild;
  bool compact = false;
};
constexpr Workload workloads[]{
    {"idle", false, false, false, false},
    {"replay", false, false, true, false},
    {"history", true, true, false, false},
    {"history_replay", true, true, true, false},
    {"full", false, true, false, true},
    {"compact", false, true, false, true, true},
};

using native_plot::submitted;
using native_plot::payload;

inline bool requested(const Workload& load, const cgpui::charts::Metrics& prior,
                      const cgpui::charts::Metrics& m, std::size_t count) {
  const std::size_t rebuild = load.rebuild, transfer = load.rebuild || load.replay;
  return m.width && m.height && m.width == prior.width && m.height == prior.height &&
         m.vertices && m.vertices <= 4 * (m.width + 2) && m.inspected &&
         m.visible == (load.frozen ? 250'000 : count) &&
         m.builds == prior.builds + rebuild && m.queries == prior.queries + rebuild &&
         m.uploads == prior.uploads + transfer &&
         (transfer ? payload(load.compact, m.bytes - prior.bytes, m) : m.bytes == prior.bytes) &&
         (rebuild || (m.visible == prior.visible && m.vertices == prior.vertices && m.inspected == prior.inspected));
}

} // namespace charts_transfer
