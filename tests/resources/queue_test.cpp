#include "cgpui/resources/queue.hpp"

#include <array>
#include <iostream>

#define CHECK(...) do { if (!(__VA_ARGS__)) { std::cerr << __LINE__ << ": " #__VA_ARGS__ "\n"; return 1; } } while (false)

int main() {
  using namespace cgpui::resources;
  using enum Priority;
  Queue q({.workers = 2, .queued = 4, .read_bytes = 100, .decoded_bytes = 500});
  constexpr Demand bg{5, background, 20, 300}, near{4, adjacent, 10, 400};
  constexpr Demand first{1, visible, 80, 200}, second{2, visible, 30, 200};
  CHECK(q.replace(std::array{bg, near, first, second, first}));
  auto a = q.take().value();
  CHECK(a.demand == first && !q.take()); // Read reservation; no priority inversion.
  CHECK(q.finish(a.ticket, 200) && !q.finish(a.ticket, 0));
  auto b = q.take().value();
  CHECK(b.demand == second && !q.take()); // Decode reservation.
  CHECK(q.replace(std::array{second, bg}) && !b.stop.stop_requested());
  const auto c = q.take().value();
  CHECK(c.demand == bg && q.stats().active == 2 && q.stats().peak_decoded == 500);
  CHECK(q.replace(std::array{first}) && b.stop.stop_requested() && c.stop.stop_requested());
  CHECK(!q.take() && q.stats().cancelled == 2);
  CHECK(!q.finish(c.ticket, 260) && !q.take());
  CHECK(!q.finish(b.ticket, 190) && q.stats().stale_bytes == 450);
  auto old = q.take().value();
  q.reset();
  CHECK(q.replace(std::array{first}) && !q.take());
  CHECK(!q.finish(old.ticket, 0));
  auto fresh = q.take().value();
  CHECK(fresh.ticket != old.ticket && !fresh.stop.stop_requested());
  CHECK(!q.finish(fresh.ticket, 201) && q.stats().rejected == 1);
  CHECK(!q.replace(std::array{Demand{1, visible, 101, 1}, Demand{2, visible, 1, 501}}));
  CHECK(!q.take() && !q.stats().active && !q.stats().decoded_bytes && !q.stats().read_bytes);
  CHECK(!q.replace(std::array{bg, near, first, second, Demand{6, adjacent, 2, 20}}));
  CHECK(q.stats().queued == 4 && q.stats().peak_queued == 4 && q.take()->demand == first);
  std::stop_token token;
  {
    Queue scoped;
    CHECK(scoped.replace(std::array{near}));
    token = scoped.take()->stop;
  }
  CHECK(token.stop_requested());

  // A visible page must be able to preempt its own neighbor even though
  // the latter remains in the next plan. Keep the reservation until ack.
  Queue serial({.workers = 1});
  CHECK(serial.replace(std::array{near}));
  auto prefetch = serial.take().value();
  CHECK(serial.replace(std::array{near, first}) && prefetch.stop.stop_requested());
  CHECK(serial.stats().queued == 2 && !serial.take() && !serial.finish(prefetch.ticket, 0));
  const auto visible_job = serial.take().value();
  CHECK(visible_job.demand == first && serial.finish(visible_job.ticket, 200));
  CHECK(serial.take()->demand == near);
  Queue split({.workers = 2, .queued = 4, .read_bytes = 100, .decoded_bytes = 600});
  CHECK(split.replace(std::array{bg}));
  auto spare = split.take().value();
  CHECK(split.replace(std::array{bg, first}) && !spare.stop.stop_requested());
  CHECK(split.replace(std::array{bg, second, near}) && spare.stop.stop_requested());
  CHECK(!split.finish(spare.ticket, 0));
  CHECK(split.take()->demand == second && split.take()->demand == near);
  // A secondary visible item displaces prefetch, but even a retained
  // secondary job must give way when the primary viewport changes.
  constexpr Demand preview{8, secondary, 0, 50};
  Queue ordered({.workers = 1});
  CHECK(ordered.replace(std::array{near, preview}));
  const auto decoding = ordered.take().value();
  CHECK(decoding.demand == preview);
  CHECK(ordered.replace(std::array{near, preview, first}) && decoding.stop.stop_requested());
  CHECK(!ordered.take() && !ordered.finish(decoding.ticket, 50));
  const auto primary = ordered.take().value();
  CHECK(primary.demand == first && ordered.finish(primary.ticket, 200));
  CHECK(ordered.take()->demand == preview && ordered.stats().stale_bytes == 50);
  return 0;
}
