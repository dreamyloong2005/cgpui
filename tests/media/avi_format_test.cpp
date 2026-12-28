#include "avi_fixture.hpp"

#include <chrono>
#include <iostream>
#include <string>
#include <utility>

namespace {
using namespace cgpui::media;
using namespace std::chrono_literals;
using namespace avi_fixture;

#define CHECK(...) do { if (!(__VA_ARGS__)) { std::cerr << __LINE__ << ": " #__VA_ARGS__ "\n"; return false; } } while (false)

// A padded, one-pixel-wide frame and a repeat in a record list, no idx1.
// Optional PCM precedes video in the stream table but follows it on disk.
Bytes file(bool top, unsigned channels, const Bytes& pcm = mono_pcm(8000), bool spaced = false) {
  Bytes main(56, 0), dib(40, 0);
  put(main, 0, 33367);
  put(main, 16, 2);
  put(main, 24, channels ? 2 : 1);
  put(main, 32, 1);
  put(main, 36, 2);
  put(dib, 0, 40);
  put(dib, 4, 1);
  put(dib, 8, top ? 0xfffffffeu : 2u);
  put(dib, 12, 1, 2);
  put(dib, 14, top ? 32 : 24, 2);
  auto header = "hdrl" + chunk("avih", main) + chunk("JUNK", "odd");
  if (channels) header += track("auds", 1, 8000, 4 / channels, pcm);
  header += track("vids", 1001, 30000, 2, dib);
  const auto id = channels ? "01dc" : "00db";
  const Bytes pixels = top ? "cbaxfedy" : "fedycbax";
  auto record = "rec " + chunk(id, pixels);
  if (spaced) record += chunk("JUNK", Bytes(131073, 'z')) + chunk(id, "lkjxihgx");
  else record += chunk(id, {});
  if (channels) record += chunk("00wb", Bytes("\x00\x80\xff\xff\x01\x00\xff\x7f", 8));
  return chunk("RIFF", "AVI " + chunk("LIST", header) + chunk("LIST", "movi" + chunk("LIST", record)));
}

bool channel_layout(const Temporary& tmp) {
  const auto open = [&](unsigned channels, std::uint32_t mask) {
    return tmp.read(file(false, channels, extended_pcm(8000, channels, mask)));
  };
  for (const auto channels : {1u, 2u}) {
    for (const auto mask : {0u, channels == 1 ? 4u : 3u}) {
      auto reader = open(channels, mask);
      CHECK(reader && (*reader)->format().channels == channels);
      CHECK((*reader)->next());
      auto audio = (*reader)->next();
      CHECK(audio && std::get<AudioBlock>(*audio).pcm == std::vector<std::int16_t>{-32768, -1, 1, 32767});
    }
  }
  CHECK(open(1, 3) == std::unexpected(Error::corrupt));
  CHECK(open(2, 4) == std::unexpected(Error::corrupt));
  CHECK(open(1, 8) == std::unexpected(Error::unsupported));  // LFE
  CHECK(open(2, 12) == std::unexpected(Error::unsupported)); // Center + LFE
  return true;
}

bool valid(const Temporary& tmp, bool top, bool mono) {
  auto opened = tmp.read(file(top, mono));
  CHECK(opened);
  auto& reader = **opened;
  CHECK(reader.format().duration == 66733us && reader.audio_finished() == !mono);
  CHECK(reader.format().channels == (mono ? 1u : 0u));
  const std::vector<std::uint8_t> expected{'a', 'b', 'c', 255, 'd', 'e', 'f', 255};
  const auto first = reader.next();
  CHECK(first && std::get<VideoFrame>(*first).rgba == expected);
  if (mono) {
    const auto audio = reader.next();
    CHECK(audio && std::get<AudioBlock>(*audio).pcm == std::vector<std::int16_t>{-32768, -1, 1, 32767});
    CHECK(reader.audio_finished() && reader.seek(126us) && !reader.audio_finished());
    const auto video = reader.next(), trimmed = reader.next();
    CHECK(video && std::get<VideoFrame>(*video).duration == 33366us - 126us);
    CHECK(trimmed && std::get<AudioBlock>(*trimmed).pts == 250us);
    CHECK(std::get<AudioBlock>(*trimmed).pcm == std::vector<std::int16_t>{1, 32767});
  }
  CHECK(reader.seek(33366us) && reader.audio_finished());
  const auto repeat = reader.next();
  CHECK(repeat && std::get<VideoFrame>(*repeat).rgba == expected);
  CHECK(std::get<VideoFrame>(*repeat).duration == 33367us);
  return true;
}

bool local_sources(const Temporary& tmp) {
  CHECK(tmp.write(file(false, true)));
  auto invalid = tmp.path.native();
  invalid.push_back(fs::path::value_type{});
  invalid += tmp.path.filename().native();
  CHECK(open_avi(fs::path(invalid)) == std::unexpected(Error::io));
  CHECK(open_avi({}) == std::unexpected(Error::io));
  auto first = open_avi(tmp.path), second = open_avi(tmp.path);
  CHECK(first && second && (*first)->seek(33366us));
  const auto late = (*first)->next(), start = (*second)->next();
  CHECK(late && start && std::get<VideoFrame>(*late).pts == 33366us);
  CHECK(std::get<VideoFrame>(*start).pts == 0us && (*first)->audio_finished());
  first->reset();
  const auto audio = (*second)->next();
  CHECK(audio && std::get<AudioBlock>(*audio).pcm.front() == -32768);
  CHECK((*second)->seek(0us) && (*second)->next());
  return true;
}

bool distant_frames(const Temporary& tmp) {
  // Distinct bottom-up pictures separated by more than a file buffer and
  // an odd padding byte. Repeated jumps must use absolute byte positions.
  auto opened = tmp.read(file(false, 0, {}, true));
  CHECK(opened);
  auto reader = std::move(*opened);
  for (auto target : {33366us, 0us, 33366us, 33366us, 0us}) {
    CHECK(reader->seek(target));
    const auto sample = reader->next();
    CHECK(sample && std::holds_alternative<VideoFrame>(*sample));
    const auto& frame = std::get<VideoFrame>(*sample);
    CHECK(frame.pts == target && frame.rgba.size() == 8);
    CHECK(frame.rgba[0] == (target == 0us ? 'a' : 'g'));
    CHECK(frame.rgba[6] == (target == 0us ? 'f' : 'l'));
  }
  return true;
}

bool exercise(const Temporary& tmp) {
  CHECK(open_avi(tmp.dir) == std::unexpected(Error::io));
  CHECK(open_avi(tmp.path) == std::unexpected(Error::io));
  CHECK(local_sources(tmp) && distant_frames(tmp) && channel_layout(tmp));
  for (bool top : {false, true})
    for (bool mono : {false, true}) CHECK(valid(tmp, top, mono));
  const auto good = file(false, true);
  CHECK(tmp.read(good.substr(0, good.size() - 1)) == std::unexpected(Error::corrupt));
  auto bad = [&](const char* id, unsigned at, std::uint32_t n, Error error = Error::corrupt) {
    auto bytes = good;
    put(bytes, bytes.find(id) + at, n);
    return tmp.read(bytes) == std::unexpected(error);
  };
  CHECK(bad("LIST", 4, 0xffffffffu) && bad("rec ", 8, 0xfffffff0u));
  CHECK(bad("01dc", 4, 7) && bad("00wb", 4, 7));
  CHECK(bad("avih", 8 + 16, 3) && bad("vids", 24, 0));
  CHECK(bad("vids", 28, 0xffffffffu, Error::limit));
  auto slow = good;
  put(slow, slow.find("vids") + 20, 0xffffffffu);
  put(slow, slow.find("vids") + 24, 1);
  CHECK(tmp.read(slow) == std::unexpected(Error::limit));
  CHECK(bad("strf", 8 + 8, 1) && bad("strf", 8, 3, Error::unsupported));
  auto dib = good;
  put(dib, dib.rfind("strf") + 8 + 8, 0x80000000u);
  CHECK(tmp.read(dib) == std::unexpected(Error::limit));
  put(dib, dib.rfind("strf") + 8 + 16, 1);
  CHECK(tmp.read(dib) == std::unexpected(Error::unsupported));
  return true;
}
} // namespace

int main() {
  const auto stamp = std::chrono::steady_clock::now().time_since_epoch().count();
  const auto dir = fs::temp_directory_path() / ("cgpui-avi-" + std::to_string(stamp));
  if (!fs::create_directory(dir)) return 1;
  return exercise({dir, dir / "sample.avi"}) ? 0 : 1;
}
