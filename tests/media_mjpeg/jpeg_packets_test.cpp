#include "cgpui/media/mjpeg.hpp"
#include "fixture.hpp"

#include <iostream>

namespace {
using namespace cgpui::media;
using namespace mjpeg_fixture;

#define CHECK(...) do { if (!(__VA_ARGS__)) { std::cerr << __LINE__ << ": " #__VA_ARGS__ "\n"; return false; } } while (false)

bool packet(const Temporary& tmp, const Bytes& bytes, bool good = false) {
  CHECK(tmp.write(movie(bytes)));
  auto opened = open_avi_mjpeg(tmp.path);
  CHECK(opened);
  const auto sample = (*opened)->next();
  if (good) {
    CHECK(sample && std::holds_alternative<VideoFrame>(*sample));
    CHECK(std::get<VideoFrame>(*sample).rgba.size() == 8 * 16 * 4);
  } else {
    CHECK(sample == std::unexpected(Error::corrupt));
    CHECK(!(*opened)->video_finished() && (*opened)->next_audio_pts() == Time{});
    CHECK((*opened)->next() == std::unexpected(Error::corrupt)); // not the following PCM
  }
  return true;
}

// Retain the original DC table. AC codes: 0 = EOB, 10 = ZRL, 1100000000000
// = (0,8), 1100000000001000 = (14,1). Both long codes exceed the fast table.
Bytes ac_scan(const Bytes& bits) {
  using namespace std::string_literals;
  auto frame = jpeg(false);
  const auto sos = frame.find("\xff\xda");
  frame.at(8) = 1; // Quantization of the first AC coefficient.
  frame.replace(sos + 14, 3, bits);
  frame.at(frame.find("\xff\xc4") + 3) = 0x2b;
  frame.replace(sos - 18, 18, "\x10\x01\x01"s + Bytes(10, 0) + "\x01\0\0\x01\0\xf0\x08\xe1"s);
  return frame;
}

bool coefficients(const Temporary& tmp) {
  using namespace std::string_literals;
  const auto gray = jpeg(false), color = jpeg(true);
  // Keep the EOI and all lengths intact. A permissive decoder may supply
  // zero bits on early EOI or ignore a partial block after the last MCU.
  CHECK(packet(tmp, Bytes(gray).erase(gray.size() - 3, 1)));
  for (std::size_t n = 1; n <= 6; ++n)
    CHECK(packet(tmp, Bytes(color).erase(color.size() - 2 - n, n)));
  auto bad_pad = color;
  bad_pad.at(color.size() - 3) = static_cast<char>(0xfa); // 10, not 11
  CHECK(packet(tmp, bad_pad));
  CHECK(packet(tmp, Bytes(gray).insert(gray.size() - 2, "\0"s)));
  CHECK(packet(tmp, Bytes(gray).insert(gray.size() - 2, "\xff\0"s))); // eight extra one bits

  // First luma block: DC 110, (0,8), +255 (stuffed FF), EOB. The five
  // remaining blocks use 1100 each, with three final one bits.
  const auto gradient = ac_scan("\xd8\0\xff\0\x66\x66\x67"s);
  {
    CHECK(tmp.write(movie(gradient)));
    auto opened = open_avi_mjpeg(tmp.path);
    CHECK(opened);
    const auto sample = (*opened)->next();
    CHECK(sample && std::holds_alternative<VideoFrame>(*sample));
    const auto& rgba = std::get<VideoFrame>(*sample).rgba;
    CHECK(rgba.size() == 8 * 16 * 4);
    CHECK(rgba[0] >= 171 && rgba[0] <= 173 && rgba[7 * 4] >= 83 && rgba[7 * 4] <= 85);
    CHECK(rgba[8 * 8 * 4] == 128);
  }
  CHECK(packet(tmp, Bytes(gradient).erase(gradient.size() - 6, 1))); // missing stuffing
  CHECK(packet(tmp, ac_scan("\xd8\0"s))); // DC and AC code present, magnitude absent

  // Three ZRLs followed by (14,1) place +1 in slot 63. No EOB is needed.
  auto last = ac_scan("\xd5\x60\x04\x73\x33\x33"s);
  CHECK(packet(tmp, last, true));
  last.at(last.find("\xff\xda") - 1) = static_cast<char>(0xf1); // same bits now name slot 64
  CHECK(packet(tmp, last));
  CHECK(packet(tmp, ac_scan("\xd5\x59\x99\x99"s))); // four ZRLs: 64 zeros for 63 AC slots
  return true;
}

bool packets(const Temporary& tmp) {
  const auto plain = jpeg(false);
  const auto sof = plain.find("\xff\xc0"), dht = plain.find("\xff\xc4"), sos = plain.find("\xff\xda");
  // A marker sequence in APP metadata is not another field or the end of a scan.
  auto metadata = plain;
  metadata.insert(2, "\xff\xe1\x00\x06\xff\xd9\xff\xd8", 8);
  CHECK(packet(tmp, metadata, true));
  CHECK(packet(tmp, Bytes(plain).erase(dht, sos - dht))); // abbreviated JPEG, no DHT
  CHECK(packet(tmp, Bytes(plain).erase(2, sof - 2)));     // no quantization table
  CHECK(packet(tmp, Bytes(plain).erase(sos + 14, 3)));   // empty entropy section
  CHECK(packet(tmp, Bytes(plain).insert(sos, plain.substr(sof, dht - sof))));
  CHECK(packet(tmp, Bytes(plain).insert(plain.size() - 2, "\xff\xd0")));
  CHECK(packet(tmp, plain + "trailing"));
  CHECK(packet(tmp, Bytes("\x89PNG\r\n\x1a\n", 8)));
  for (const auto at : {std::size_t{1}, std::size_t{5}, std::size_t{6}, std::size_t{7},
                        sof + 1, sof + 4, sof + 6, sof + 11, sof + 12, dht + 4, dht + 5,
                        dht + 21, sos + 4, sos + 5, sos + 6, sos + 13}) {
    auto bad = plain;
    bad.at(at) = at == 7 ? 0 : static_cast<char>(0xff);
    CHECK(packet(tmp, bad));
  }
  // Truncate at each marker or entropy byte, keeping the RIFF container valid.
  for (std::size_t n = 1; n < plain.size(); ++n) CHECK(packet(tmp, plain.substr(0, n)));
  return true;
}

bool index(const Temporary& tmp) {
  auto bad = movie();
  bad.replace(bad.find("00dc"), 4, "00db");
  CHECK(tmp.write(bad) && open_avi_mjpeg(tmp.path) == std::unexpected(Error::corrupt));
  bad = movie();
  bad.replace(bad.find("strf") + 8 + 16, 4, "XVID");
  CHECK(tmp.write(bad) && open_avi_mjpeg(tmp.path) == std::unexpected(Error::unsupported));
  // Grow a compressed packet without allocating a frame-sized test string.
  auto big = movie("xy");
  constexpr auto extra = 16u * 1024 * 1024;
  const auto at = big.find("00dc") + 8;
  for (const auto pos : {std::size_t{4}, big.find("movi") - 4, big.find("rec ") - 4})
    put(big, pos, static_cast<unsigned>(big.size() - pos - 4) + extra);
  put(big, at - 4, extra + 2);
  std::ofstream out(tmp.path, std::ios::binary);
  out << big.substr(0, at);
  out.seekp(extra, std::ios::cur);
  out << big.substr(at);
  out.close();
  CHECK(out && open_avi_mjpeg(tmp.path) == std::unexpected(Error::limit));
  return true;
}
} // namespace

int main() {
  const auto stamp = std::chrono::steady_clock::now().time_since_epoch().count();
  const auto dir = fs::temp_directory_path() / ("cgpui-mjpeg-packets-" + std::to_string(stamp));
  if (!fs::create_directory(dir)) return 1;
  const Temporary tmp{dir, dir / "sample.avi"};
  if (!packets(tmp) || !coefficients(tmp) || !index(tmp)) return 1;
  std::cout << "MJPG packet boundaries, tables and index limits OK\n";
  return 0;
}
