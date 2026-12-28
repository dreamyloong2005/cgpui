#pragma once

#include <algorithm>
#include <cstdint>
#include <vector>

namespace range_session_fixture {
// Mono PCM16, one distinct positive marker per second, no file or socket.
inline std::vector<std::uint8_t> wave(unsigned marker) {
  constexpr unsigned payload = 16 * 8000 * 2;
  std::vector<std::uint8_t> data(44 + payload);
  auto put = [&](unsigned offset, unsigned value) {
    for (unsigned i = 0; i < 4; ++i) data[offset + i] = static_cast<std::uint8_t>(value >> (8 * i));
  };
  std::copy_n("RIFF", 4, data.begin());
  put(4, 36 + payload);
  std::copy_n("WAVEfmt ", 8, data.begin() + 8);
  put(16, 16);
  data[20] = data[22] = 1;
  put(24, 8000);
  put(28, 16000);
  data[32] = 2;
  data[34] = 16;
  std::copy_n("data", 4, data.begin() + 36);
  put(40, payload);
  for (unsigned i = 0; i < payload; i += 2) data[44 + i] = static_cast<std::uint8_t>(marker + i / 16000);
  return data;
}
} // namespace range_session_fixture
