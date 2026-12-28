#include "probe.hpp"

#include <algorithm>
#include <array>
#include <iostream>

namespace lab::native {
namespace {
#define CHECK(...) do { if (!(__VA_ARGS__)) { std::cerr << __LINE__ << ": " #__VA_ARGS__ "\n"; return false; } } while (false)

void advance(std::array<Job, 4>& row) {
  std::ranges::rotate(row, row.begin() + 1);
  for (auto& job : row) ++job.state->phase;
}

} // namespace

bool sequence(cgpui::Renderer& renderer, cgpui::Size size, Retirement& audit, Job& retained) {
  const auto info = renderer.backend_info();
  std::array<Job, 4> row;
  for (unsigned i = 0; i < row.size(); ++i) {
    row[i] = make(info.backend, i);
    CHECK(row[i].pass && !row[i].pass->expired());
  }
  const auto extra = make(info.backend, 7);
  const auto full = make(info.backend, 8, 2048);
  CHECK(extra.pass && full.pass);
  // Four targets, one duplicate under a different ID and one wholly
  // clipped fifth target. The bitmap also uses the native images' ID.
  CHECK(submit(renderer, row, true, 1, true, &extra));
  CHECK(audit.stable(4));
  CHECK(reject(renderer, std::array{row[0], row[1], row[2], row[3], extra}, "targets"));
  CHECK(reject(renderer, std::array{row[0], full}, "pixels"));
  CHECK(!extra.state->calls && !full.state->calls && audit.stable(4));
  advance(row);
  // The bitmap must survive invalidation requests in both failed frames.
  CHECK(submit(renderer, row, true));
  const auto previous = renderer.last_frame_pixels()->rgba8;
  for (unsigned i = 0; i < 12; ++i) {
    advance(row);
    CHECK(submit(renderer, row, false));
  }
  CHECK(renderer.last_frame_pixels() && renderer.last_frame_pixels()->rgba8 == previous);
  for (const auto& job : row) CHECK(job.state->calls == 14);
  std::cout << "native.uncaptured frames=12 callbacks=48\n";
  advance(row);
  CHECK(submit(renderer, row, true) && audit.stable(4));
  CHECK(clear_frame(renderer, true) && audit.drained("empty"));
  CHECK(renderer.resize(size, {2}));
  advance(row);
  CHECK(submit(renderer, row, true, 2, true) && audit.stable(8));
  for (const auto& job : row) CHECK(job.state->calls == 16);
  retained = row.front();
  return renderer.backend_info().device_generation == info.device_generation;
}

} // namespace lab::native
