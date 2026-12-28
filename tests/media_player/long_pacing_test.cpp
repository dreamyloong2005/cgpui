#include "long_pacing.hpp"
#include "../media/session_output_fixture.hpp"

namespace {
using namespace long_probe;
using namespace session_output_fixture;

bool windows() {
  Pacing pacing;
  const Clock::time_point t{};
  pacing.start(t);
  pacing.record(t + 25ms, t + 27ms, 0);
  pacing.record(t + 28ms, t + 53ms, 17);
  const auto a = pacing.take();
  CHECK(a.polls == 2 && a.advances == 1 && a.late_polls == 1 && a.slow_polls == 1 && !a.failed);
  CHECK(a.max_gap == 25ms && a.max_poll == 25ms && a.max_cursor_gap == 53ms);
  CHECK(!pacing.take().polls);
  pacing.record(t + 60ms, t + 61ms, 17);
  pacing.record(t + 65ms, t + 67ms, std::nullopt);
  const auto b = pacing.take();
  CHECK(b.polls == 2 && !b.advances && !b.late_polls && !b.slow_polls && b.failed == 1);
  CHECK(b.max_gap == 7ms && b.max_poll == 2ms && b.max_cursor_gap == 14ms);
  pacing.start(t + 2s);
  pacing.record(t + 2001ms, t + 2002ms, 18);
  const auto c = pacing.take();
  CHECK(c.max_gap == 1ms && c.max_cursor_gap == 2ms && c.advances == 1);
  return true;
}

bool forwarding() {
  Pacing pacing;
  Probe p;
  const auto open = measured(factory(p), pacing);
  p.offline = true;
  CHECK(open({}) == std::unexpected(Error::unavailable));
  p.offline = false;
  auto output = open({1s, 8000, 1});
  CHECK(output && *output);
  auto& out = **output;
  CHECK(out.supports_rate() && out.rate(1) && p.speed == 1 && out.gain(0) && p.gain == 0);
  CHECK(out.submit({0, 0, 0, 0}) && out.status()->submitted == 4 && !pacing.take().polls);
  CHECK(out.running(true));
  p.consumed = 2;
  CHECK(out.status()->played == 2 && pacing.take().advances == 1);
  CHECK(out.running(false) && out.status()->played == 2 && !pacing.take().polls);
  CHECK(out.running(true) && out.reset() && out.status()->played == 0 && !pacing.take().polls);
  CHECK(out.running(true));
  p.offline = true;
  CHECK(out.status() == std::unexpected(Error::unavailable) && pacing.take().failed == 1);
  return true;
}
} // namespace

int main() { return windows() && forwarding() ? 0 : 1; }
