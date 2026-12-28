// Observe the existing audio service only. Never change endpoints or open a
// playback stream. A real notification can arrive during any ordinary wait.
#include <iostream>
#ifdef __APPLE__
#include <TargetConditionals.h>
#endif

#if defined(_WIN32) || (defined(__linux__) && !defined(__ANDROID__)) || (defined(__APPLE__) && TARGET_OS_OSX)
#ifdef _WIN32
#include "cgpui/media/xaudio.hpp"
#elif defined(__APPLE__)
#include "cgpui/media/coreaudio_devices.hpp"
#else
#include "cgpui/media/pulse.hpp"
#endif

#include <chrono>
#include <cstdlib>
#include <semaphore>
#include <stop_token>
#include <string_view>
#include <thread>

namespace {
using namespace cgpui::media;
using namespace std::chrono_literals;
using Clock = std::chrono::steady_clock;

#ifdef _WIN32
constexpr auto subscribe = watch_xaudio_devices;
#elif defined(__APPLE__)
constexpr auto subscribe = watch_coreaudio_devices;
#else
constexpr auto subscribe = watch_pulse_devices;
#endif

#define CHECK(...) do { if (!(__VA_ARGS__)) { std::cerr << "media.watch failed line=" << __LINE__ << '\n'; return false; } } while (false)

bool interrupt(OutputWatch& watch, unsigned& events) {
  std::stop_source stop;
  std::binary_semaphore entering{0};
  Clock::time_point requested;
  std::jthread sender([&] {
    entering.acquire();
    // Allow the owner to enter a long wait. The sender touches only the
    // stop source, never the watcher or any native device object.
    std::this_thread::sleep_for(60ms);
    requested = Clock::now();
    stop.request_stop();
  });
  entering.release();
  for (unsigned i = 0; i < 64; ++i) {
    const auto result = watch.wait(5s, stop.get_token());
    if (!result) {
      const auto returned = Clock::now();
      sender.join();
      CHECK(result.error() == Error::cancelled && returned >= requested && returned - requested < 2s);
      return true;
    }
    CHECK(*result); // Timing out the entire 5 seconds is not cancellation.
    ++events;
    std::this_thread::sleep_for(2ms);
  }
  std::cerr << "media.watch notification limit reached without cancellation\n";
  return false;
}

bool exercise() {
  constexpr unsigned cycles = 4;
  unsigned events = 0, timeouts = 0;
  for (unsigned i = 0; i < cycles; ++i) {
    auto opened = subscribe();
    CHECK(opened && *opened);
    auto& watch = **opened;
    CHECK(watch.wait(-1ms) == std::unexpected(Error::unsupported));
    CHECK(watch.wait(60'001ms) == std::unexpected(Error::unsupported));
    const auto poll = [&] {
      const auto begin = Clock::now();
      const auto result = watch.wait(0ms);
      CHECK(result && Clock::now() - begin < 1s);
      if (*result) ++events;
      return true;
    };
    CHECK(poll());
    const auto begin = Clock::now();
    const auto result = watch.wait(50ms);
    const auto elapsed = Clock::now() - begin;
    CHECK(result && elapsed < 2s);
    if (*result) ++events;
    else {
      CHECK(elapsed >= 35ms); // A timeout must not behave like a zero poll.
      ++timeouts;
    }
    std::stop_source stopped;
    stopped.request_stop();
    CHECK(watch.wait(60s, stopped.get_token()) == std::unexpected(Error::cancelled));
    CHECK(interrupt(watch, events));
    CHECK(poll()); // Cancellation belongs to one wait, not the subscription.
  }
  std::cout << "media.watch cycles=" << cycles << " timeouts=" << timeouts
            << " notifications=" << events << " interrupted=" << cycles << '\n';
  return true;
}
} // namespace
#endif

int main() {
#if defined(_WIN32) || (defined(__linux__) && !defined(__ANDROID__)) || (defined(__APPLE__) && TARGET_OS_OSX)
  const auto* enabled = std::getenv("CGPUI_TEST_AUDIO");
  if (enabled && std::string_view(enabled) == "1") {
    bool ok = false;
    // One owner thread (MTA on Windows) registers, waits and unregisters.
    std::jthread worker([&] { ok = exercise(); });
    worker.join();
    return ok ? 0 : 1;
  }
#endif
  std::cout << "SKIP: Windows, Linux or macOS and CGPUI_TEST_AUDIO=1 required for endpoint notifications\n";
  return 0;
}
