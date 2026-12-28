// Observe existing HAL endpoints only. Do not open a stream, change routing
// or print machine-specific UIDs or labels. A headless Mac can have no output.
#include <iostream>

#if defined(__APPLE__)
#include <TargetConditionals.h>
#endif

#if defined(__APPLE__) && TARGET_OS_OSX
#include "cgpui/core/utf8.hpp"
#include "cgpui/media/coreaudio_devices.hpp"

#include <chrono>
#include <cstdlib>
#include <set>
#include <thread>

namespace {
using namespace cgpui::media;
using namespace std::chrono_literals;
using Clock = std::chrono::steady_clock;

#define CHECK(...) do { if (!(__VA_ARGS__)) { \
  std::cerr << "coreaudio.devices failed line=" << __LINE__ << '\n'; return false; \
} } while (false)

bool snapshot(bool require_output) {
  const auto devices = coreaudio_devices();
  CHECK(devices && devices->size() <= output_device_limit);
  CHECK(!require_output || !devices->empty());
  std::set<std::string_view> ids;
  for (const auto& device : *devices) {
    CHECK(!device.id.empty() && device.id.size() <= output_device_id_limit && ids.insert(device.id).second);
    CHECK(!device.id.contains('\0') && cgpui::utf8::valid(device.id));
    CHECK(!device.label.empty() && device.label.size() <= 4096);
    CHECK(!device.label.contains('\0') && cgpui::utf8::valid(device.label));
  }
  std::cout << "coreaudio.devices count=" << devices->size() << '\n';
  return true;
}

bool interrupt(OutputWatch& watch, unsigned& events) {
  std::stop_source stop;
  Clock::time_point requested;
  std::jthread sender([&] {
    std::this_thread::sleep_for(60ms);
    requested = Clock::now();
    stop.request_stop();
  });
  for (unsigned i = 0; i < 64; ++i) {
    auto result = watch.wait(5s, stop.get_token());
    if (!result) {
      const auto returned = Clock::now();
      sender.join();
      CHECK(result.error() == Error::cancelled && returned >= requested && returned - requested < 2s);
      return true;
    }
    CHECK(*result);
    ++events;
    std::this_thread::sleep_for(2ms);
  }
  return false;
}

bool exercise() {
  const auto* enabled = std::getenv("CGPUI_TEST_AUDIO");
  const bool require_output = enabled && std::string_view(enabled) == "1";
  unsigned events = 0, timeouts = 0;
  for (int cycle = 0; cycle < 4; ++cycle) {
    auto opened = watch_coreaudio_devices();
    CHECK(opened && *opened);
    auto& watch = **opened;
    CHECK(snapshot(require_output));
    CHECK(watch.wait(-1ms) == std::unexpected(Error::unsupported));
    CHECK(watch.wait(60'001ms) == std::unexpected(Error::unsupported));
    std::stop_source stopped;
    stopped.request_stop();
    CHECK(watch.wait(60s, stopped.get_token()) == std::unexpected(Error::cancelled));
    CHECK(interrupt(watch, events));
    // Stop applies to one wait, not the subscription.
    const auto poll = Clock::now();
    const auto pending = watch.wait(0ms);
    CHECK(pending && Clock::now() - poll < 1s);
    if (*pending) ++events;
    const auto begin = Clock::now();
    const auto result = watch.wait(50ms);
    const auto elapsed = Clock::now() - begin;
    CHECK(result && elapsed < 2s);
    if (*result) {
      ++events;
      CHECK(snapshot(require_output));
    } else {
      CHECK(elapsed >= 35ms);
      ++timeouts;
    }
  }
  std::cout << "coreaudio.watch cycles=4 interrupted=4 timeouts=" << timeouts
            << " notifications=" << events << '\n';
  return true;
}
} // namespace
#endif

int main() {
#if defined(__APPLE__) && TARGET_OS_OSX
  bool ok = false;
  std::jthread worker([&] { ok = exercise(); });
  worker.join();
  return ok ? 0 : 1;
#else
  std::cout << "SKIP: macOS required for Core Audio endpoint enumeration and notifications\n";
  return 0;
#endif
}
