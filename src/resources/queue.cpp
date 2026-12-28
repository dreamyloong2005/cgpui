#include "cgpui/resources/queue.hpp"
#include "priority_internal.hpp"

#include <algorithm>
#include <vector>

namespace cgpui::resources {

struct Queue::State {
  struct Active {
    std::uint64_t ticket;
    Demand demand;
    std::stop_source stop;
    bool retained = false;
  };
  Limits limits;
  std::uint64_t sequence = 0;
  QueueStats stats;
  std::vector<Active> active;
  std::vector<Demand> pending;
};

Queue::Queue(Limits limits) : state_(std::make_unique<State>()) {
  state_->limits = limits;
}

Queue::~Queue() { reset(); }

bool Queue::replace(std::span<const Demand> demands) {
  auto& s = *state_;
  const auto& cap = s.limits;
  auto& stats = s.stats;
  const auto before = stats.rejected;
  s.pending.clear();
  for (const auto level : detail::service_order) {
    for (const auto& demand : demands) {
      if (demand.priority != level) continue;
      if (!cap.workers || !demand.decoded_bytes || demand.decoded_bytes > cap.decoded_bytes ||
          demand.read_bytes > cap.read_bytes) {
        ++stats.rejected;
        continue;
      }
      if (std::ranges::find(s.pending, demand.key, &Demand::key) != s.pending.end()) continue;
      if (s.pending.size() == cap.queued) {
        ++stats.rejected;
        continue;
      }
      s.pending.push_back(demand);
    }
  }
  // Plan the next wave without stealing a worker or byte reservation from
  // a higher priority. Within each tier prefer jobs already in progress.
  // A displaced prefetch stays pending until it can start a new ticket.
  auto room = cap;
  for (auto& job : s.active) job.retained = false;
  const auto reserve = [&](const Demand& d) {
    if (!room.workers || d.read_bytes > room.read_bytes || d.decoded_bytes > room.decoded_bytes)
      return false;
    --room.workers;
    room.read_bytes -= d.read_bytes;
    room.decoded_bytes -= d.decoded_bytes;
    return true;
  };
  for (auto level : detail::service_order) {
    for (auto& job : s.active) {
      if (job.stop.stop_requested()) continue;
      auto match = std::ranges::find(s.pending, job.demand.key, &Demand::key);
      if (match == s.pending.end() || match->priority != level) continue;
      if (match->read_bytes != job.demand.read_bytes ||
          match->decoded_bytes != job.demand.decoded_bytes || !reserve(*match)) continue;
      job.demand.priority = level;
      job.retained = true;
      s.pending.erase(match);
    }
    for (const auto& d : s.pending)
      if (d.priority == level && !reserve(d)) room.workers = 0;
  }
  for (auto& job : s.active) {
    if (job.stop.stop_requested() || job.retained) continue;
    job.stop.request_stop();
    ++stats.cancelled;
  }
  stats.queued = s.pending.size();
  stats.peak_queued = std::max(stats.peak_queued, stats.queued);
  return stats.rejected == before;
}

void Queue::reset() { replace({}); }

std::optional<Work> Queue::take() {
  auto& s = *state_;
  auto& stats = s.stats;
  if (s.pending.empty() || stats.active >= s.limits.workers) return {};
  const auto demand = s.pending.front();
  // Do not let low-priority work consume the reservations needed by
  // the oldest visible miss. Cancelled jobs are still charged until finish.
  if (demand.read_bytes > s.limits.read_bytes - stats.read_bytes ||
      demand.decoded_bytes > s.limits.decoded_bytes - stats.decoded_bytes) return {};
  s.pending.erase(s.pending.begin());
  auto& active = s.active.emplace_back(++s.sequence, demand, std::stop_source{});
  ++stats.started;
  --stats.queued;
  ++stats.active;
  stats.read_bytes += demand.read_bytes;
  stats.decoded_bytes += demand.decoded_bytes;
  stats.peak_active = std::max(stats.peak_active, stats.active);
  stats.peak_read = std::max(stats.peak_read, stats.read_bytes);
  stats.peak_decoded = std::max(stats.peak_decoded, stats.decoded_bytes);
  return Work{active.ticket, demand, active.stop.get_token()};
}

bool Queue::finish(std::uint64_t ticket, std::size_t actual_bytes) {
  auto& s = *state_;
  auto& stats = s.stats;
  const auto job = std::ranges::find(s.active, ticket, &State::Active::ticket);
  if (job == s.active.end()) return false;
  const auto& demand = job->demand;
  --stats.active;
  stats.read_bytes -= demand.read_bytes;
  stats.decoded_bytes -= demand.decoded_bytes;
  const auto stale = job->stop.stop_requested();
  const auto excess = actual_bytes > demand.decoded_bytes;
  if (stale) {
    ++stats.stale;
    stats.stale_bytes += actual_bytes;
  } else if (excess) ++stats.rejected;
  s.active.erase(job);
  return !stale && !excess;
}

QueueStats Queue::stats() const { return state_->stats; }

} // namespace cgpui::resources
