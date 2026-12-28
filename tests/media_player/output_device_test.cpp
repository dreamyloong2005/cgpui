// Explicit endpoint selection. Never print machine-specific IDs or labels.
#include <iostream>
#ifdef __APPLE__
#include <TargetConditionals.h>
#endif

#if defined(_WIN32) || (defined(__linux__) && !defined(__ANDROID__)) || (defined(__APPLE__) && TARGET_OS_OSX)
#include "cgpui/core/utf8.hpp"
#ifdef _WIN32
#include "cgpui/media/xaudio.hpp"
#elif defined(__APPLE__)
#include "cgpui/media/coreaudio.hpp"
#include "cgpui/media/coreaudio_devices.hpp"
#else
#include "cgpui/media/pulse.hpp"
#endif

#include <chrono>
#include <cstdlib>
#include <set>
#include <string>
#include <string_view>
#include <thread>
#include <vector>

namespace {
using namespace cgpui::media;
using namespace std::chrono_literals;
using Clock = std::chrono::steady_clock;

#define CHECK(...) do { if (!(__VA_ARGS__)) { std::cerr << "media.devices failed line=" << __LINE__ << '\n'; return false; } } while (false)

constexpr Format format{1s, 48'000, 2};
static_assert(output_device_id_limit == 1024 && output_device_limit == 256);
#ifdef _WIN32
constexpr auto enumerate = xaudio_devices;
constexpr auto select_device = open_xaudio_device;
constexpr auto missing = "{0.0.0.00000000}.{00000000-0000-0000-0000-000000000000}";
#elif defined(__APPLE__)
constexpr auto enumerate = coreaudio_devices;
constexpr auto select_device = open_coreaudio_device;
constexpr auto missing = "cgpui-test-missing-uid-000000000000";
#else
constexpr auto enumerate = pulse_devices;
constexpr auto select_device = open_pulse_device;
constexpr auto missing = "cgpui-test-missing-output-000000000000";
#endif

bool invalid_ids() {
#if defined(__linux__) && !__has_include(<pulse/pulseaudio.h>)
  std::cout << "SKIP: PulseAudio headers unavailable for ID validation\n";
#else
  // Invalid IDs are rejected before any device or server can be opened.
  const auto rejects = [](std::string_view id) {
    return select_device(format, id) == std::unexpected(Error::unsupported);
  };
  CHECK(rejects({}));
  CHECK(rejects(std::string(output_device_id_limit + 1, 'x')));
  CHECK(rejects(std::string_view("x\0y", 3)));
  CHECK(rejects("\x80") && rejects("\xc0\xaf") && rejects("\xed\xa0\x80") && rejects("\xf0\x9f"));
  std::cout << "media.devices invalid_ids=7\n";
#endif
  return true;
}

bool consume(AudioOutput& output) {
  constexpr std::size_t frames = 4800;
  const std::vector<std::int16_t> silence(frames * format.channels, 0);
  CHECK(output.gain(0) && output.supports_rate() && output.submit(silence));
  const auto before = output.status();
  CHECK(before && before->submitted == frames && !before->played && before->queued == 1);
  CHECK(output.reset());
  const auto reset = output.status();
  CHECK(reset && !reset->submitted && !reset->played && !reset->queued);
  CHECK(output.gain(0) && output.rate(1.25F) && output.submit(silence) && output.submit(silence));
  CHECK(output.running(true));
  const auto deadline = Clock::now() + 5s;
  std::uint64_t last = 0;
  for (;;) {
    const auto s = output.status();
    CHECK(s && s->submitted == 2 * frames && s->played >= last && s->played <= s->submitted && s->queued <= 2);
    last = s->played;
    if (!s->queued && last == s->submitted) break;
    CHECK(Clock::now() < deadline);
    std::this_thread::sleep_for(3ms);
  }
  CHECK(output.running(false));
  std::cout << "media.devices played=" << last << " submitted=" << 2 * frames << '\n';
  return true;
}

bool exercise(bool authorized) {
  CHECK(invalid_ids());
  if (!authorized) {
    std::cout << "SKIP: set CGPUI_TEST_AUDIO=1 for muted endpoint selection\n";
    return true;
  }
  const auto list = enumerate();
  CHECK(list && !list->empty() && list->size() <= output_device_limit);
  std::set<std::string_view> ids;
  for (const auto& device : *list) {
    CHECK(!device.id.empty() && device.id.size() <= output_device_id_limit && ids.insert(device.id).second);
    CHECK(!device.id.contains('\0') && cgpui::utf8::valid(device.id));
    CHECK(!device.label.empty() && !device.label.contains('\0') && cgpui::utf8::valid(device.label));
  }
  std::cout << "media.devices count=" << ids.size() << '\n';
  CHECK(!ids.contains(missing) && select_device(format, missing) == std::unexpected(Error::unavailable));
  for (const auto& device : *list) {
    // A valid prefix followed by NUL must not silently open the prefix.
    CHECK(select_device(format, device.id + '\0') == std::unexpected(Error::unsupported));
    auto output = select_device(format, device.id);
    if (!output && output.error() == Error::unavailable) continue; // Snapshot may be stale.
    CHECK(output && *output);
    return consume(**output);
  }
  return false;
}
} // namespace
#endif

int main() {
#if defined(_WIN32) || (defined(__linux__) && !defined(__ANDROID__)) || (defined(__APPLE__) && TARGET_OS_OSX)
  const auto* enabled = std::getenv("CGPUI_TEST_AUDIO");
  bool ok = false;
  std::jthread worker([&] { ok = exercise(enabled && std::string_view(enabled) == "1"); });
  worker.join();
  return ok ? 0 : 1;
#else
  std::cout << "SKIP: Windows, Linux or macOS required for endpoint selection\n";
  return 0;
#endif
}
