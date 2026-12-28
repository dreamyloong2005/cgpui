#pragma once

#include "cgpui/media/range_wave.hpp"
#include "../media/session_output_fixture.hpp"
#include "session_wave.hpp"

#include <algorithm>

namespace range_session_fixture {
using namespace cgpui::media;
using namespace std::chrono_literals;
namespace fake = session_output_fixture;

struct Host {
  const std::thread::id owner = std::this_thread::get_id();
  const std::vector<std::uint8_t> original = wave(1), replacement = wave(25);
  std::stop_source revoke;
  std::atomic<bool> armed{}, bad{};
  std::binary_semaphore entered{0};
  std::atomic<unsigned> opens{}, reads{}, at_six{}, interrupted{};
  std::atomic<std::uint64_t> transferred{};

  auto open(bool next, std::stop_token token) {
    ++opens;
    const auto worker = std::this_thread::get_id();
    if (worker == owner) bad = true;
    const std::string tag = next ? "\"two\"" : "\"one\"";
    ReadRange read = [this, worker, next, tag](std::uint64_t first, std::span<std::uint8_t> out,
                                               std::string_view match, std::stop_token stop) -> Result<RangeReply> {
      const auto& bytes = next ? replacement : original;
      ++reads;
      if (first == 44 + 6 * 16000) ++at_six;
      if (std::this_thread::get_id() != worker || match != tag || out.empty() || out.size() > 65536 ||
          first > bytes.size() || out.size() > bytes.size() - first) {
        bad = true;
        return std::unexpected(Error::io);
      }
      if (armed.exchange(false)) {
        if (next || first != 44 + 6 * 16000 || !stop.stop_possible()) bad = true;
        std::binary_semaphore wake{0};
        std::stop_callback cancel(stop, [&] { wake.release(); });
        entered.release();
        if (!wake.try_acquire_for(5s)) {
          bad = true;
          return std::unexpected(Error::io);
        }
        ++interrupted;
        // Simulate a valid but late transport completion after cancellation.
      }
      std::copy_n(bytes.data() + first, out.size(), out.data());
      transferred += out.size();
      return RangeReply{206, first, first + out.size() - 1, bytes.size(), out.size(), tag, true};
    };
    return open_range_wave({true, original.size(), tag, std::move(read),
                            next ? std::stop_token{} : revoke.get_token()}, token);
  }
};

inline bool until(auto predicate) {
  const auto end = std::chrono::steady_clock::now() + 5s;
  do {
    if (predicate()) return true;
    std::this_thread::sleep_for(1ms);
  } while (std::chrono::steady_clock::now() < end);
  return false;
}
} // namespace range_session_fixture
