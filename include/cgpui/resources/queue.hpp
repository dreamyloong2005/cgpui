#pragma once

#include <cstddef>
#include <cstdint>
#include <memory>
#include <optional>
#include <span>
#include <stop_token>

namespace cgpui::resources {

using Key = std::uint64_t;
// secondary is visible too: it may upload and wake the owner, but yields
// to visible work and precedes adjacent/background CPU-only prefetch.
enum class Priority { visible, adjacent, background, secondary };

struct Demand {
  Key key;
  Priority priority;
  std::size_t read_bytes;
  std::size_t decoded_bytes;
  bool operator==(const Demand&) const = default;
};

struct Limits {
  std::size_t workers = 2;
  std::size_t queued = 96;
  std::size_t read_bytes = 8 * 1024 * 1024;
  std::size_t decoded_bytes = 32 * 1024 * 1024;
};

struct Work {
  std::uint64_t ticket;
  Demand demand;
  std::stop_token stop;
};

struct QueueStats {
  std::size_t queued = 0, active = 0, peak_queued = 0, peak_active = 0;
  std::size_t read_bytes = 0, decoded_bytes = 0;
  std::size_t peak_read = 0, peak_decoded = 0;
  std::size_t started = 0, cancelled = 0, stale = 0, stale_bytes = 0, rejected = 0;
};

// Owner-thread scheduler. replace describes the complete set of outstanding
// misses. The same key must denote immutable contents until reset. Pass only
// Work to a worker. Each ticket needs finish, even after cancellation.
class Queue {
 public:
  explicit Queue(Limits limits = {});
  ~Queue();
  Queue(const Queue&) = delete;
  Queue& operator=(const Queue&) = delete;

  // Highest priority wins; preserve order within each priority. Excess or
  // impossible requests are rejected, not queued for unbounded retry.
  bool replace(std::span<const Demand> demands);
  void reset();
  [[nodiscard]] std::optional<Work> take();
  // True only for a current result within its declared output reservation.
  [[nodiscard]] bool finish(std::uint64_t ticket, std::size_t actual_bytes);
  [[nodiscard]] QueueStats stats() const;

 private:
  struct State;
  std::unique_ptr<State> state_;
};

} // namespace cgpui::resources
