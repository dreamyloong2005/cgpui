#include "heap_probe.hpp"

#include <sstream>
#include <string>

namespace {
using namespace lab::scene3d::probe;

bool rollup() {
  const auto sample = parse_smaps_rollup(
      "1000-ffff ---p [rollup]\nRss:    8388608 kB\nPss_Anon:   432 kB\nAnonymous:\t640 kB\n");
  if (!sample || sample->rss_bytes != 8589934592ULL || sample->rss_anon_bytes != 655360) return false;
  if (!parse_smaps_rollup("Anonymous: 0 kB\nRss: 1 kB\n")) return false;
  for (const auto invalid : {
      "Pss: 1 kB\nAnonymous: 0 kB\n",
      "Rss: 1 kB\nPss_Anon: 0 kB\n",
      "Rss: 1 kB\nRss: 1 kB\nAnonymous: 0 kB\n",
      "Rss: 1 kB\nAnonymous: 0 kB\nAnonymous: 0 kB\n",
      "Rss: 1 kB\nAnonymous: 1 kB",
      "Rss: 1 kB\nAnonymous: 2 kB\n",
      "Rss: 1 kB\nAnonymous: -1 kB\n",
      "Rss: 1 MB\nAnonymous: 0 kB\n",
      "Rss: 1x kB\nAnonymous: 0 kB\n",
      "Rss: 18014398509481984 kB\nAnonymous: 0 kB\n"}) {
    if (parse_smaps_rollup(invalid)) return false;
  }
  return true;
}

bool experiment() {
  HeapProbe probe;
  std::ostringstream log;
  if (!HeapProbe::supported())
    return !probe.drained(log, 1) && !probe.closed(log, 1) && !probe.idle_trim(log, 1) && log.str().empty();
  if (!probe.drained(log, 1)) return false;
  if (!probe.closed(log, 1) || !probe.closed(log, 2) || !probe.idle_trim(log, 2)) return false;
  if (probe.idle_trim(log, 2) || probe.closed(log, 3) || probe.drained(log, 3)) return false;
  std::istringstream records(log.str());
  std::string line;
  for (const auto stage : {"drained cycle=1", "closed cycle=1", "closed cycle=2",
                           "before_trim cycle=2", "after_trim cycle=2"}) {
    if (!std::getline(records, line) || !line.starts_with(std::string("scene3d.heap stage=") + stage + " "))
      return false;
    for (const auto field : {" rss_bytes=", " rss_anon_bytes=", " arena_bytes=", " uordblks_bytes=",
                             " fordblks_bytes=", " hblkhd_bytes="}) {
      if (!line.contains(field)) return false;
    }
    if (line.contains(" trim_result=") != line.contains("stage=after_trim")) return false;
  }
  return !std::getline(records, line);
}
} // namespace

int main() {
  return rollup() && experiment() ? 0 : 1;
}
