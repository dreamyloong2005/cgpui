#include "cgpui/media/avi.hpp"
#include "cgpui/media/range_avi.hpp"

#include <chrono>
#include <cstdint>
#include <cstdlib>
#include <filesystem>
#include <fstream>
#include <iostream>
#include <span>
#include <stop_token>
#include <string>
#include <string_view>
#include <variant>

namespace {
using namespace cgpui::media;
using namespace std::chrono_literals;
#define CHECK(...) do { if (!(__VA_ARGS__)) { std::cerr << "Range AVI sync line " << __LINE__ << '\n'; return false; } } while (false)

// scripts/dev/media_tools/avi.py: RIFF + hdrl + LIST/movi, 150 pairs, idx1.
constexpr std::uint64_t movie = 12 + 300 + 12;
constexpr std::uint64_t index_at = movie + 150 * (8 + 320 * 180 * 3 + 8 + 1920 * 4);
constexpr std::uint64_t length = index_at + 8 + 300 * 16;
constexpr std::string_view tag = "\"sync-avi-1\"";

struct LocalRanges {
  std::ifstream file;
  bool opening = true, invalid = false, header = false, index = false;
  unsigned reads = 0;

  RangeGrant grant() {
    return {true, length, std::string(tag),
      [this](std::uint64_t first, std::span<std::uint8_t> out, std::string_view etag,
             std::stop_token stop) -> Result<RangeReply> {
        ++reads;
        if (stop.stop_requested() || etag != tag || out.empty() || out.size() > 65536 ||
            first >= length || out.size() > length - first ||
            (opening && first < index_at && first + out.size() > movie)) {
          invalid = true;
          return std::unexpected(Error::io);
        }
        file.seekg(static_cast<std::streamoff>(first));
        if (!file.read(reinterpret_cast<char*>(out.data()), static_cast<std::streamsize>(out.size())))
          return std::unexpected(Error::io);
        if (opening && first == 0) header = true;
        if (opening && first + out.size() == length) index = true;
        return RangeReply{206, first, first + out.size() - 1, length, out.size(), std::string(tag), true};
      }, {}};
  }
};

bool same_next(Decoder& local, Decoder& range, unsigned& video, unsigned& audio) {
  CHECK(local.audio_finished() == range.audio_finished() && local.video_finished() == range.video_finished());
  CHECK(local.next_audio_pts() == range.next_audio_pts());
  const auto expected = local.next(), actual = range.next();
  CHECK(expected && actual && expected->index() == actual->index());
  if (const auto* v = std::get_if<VideoFrame>(&*expected)) {
    const auto& frame = std::get<VideoFrame>(*actual);
    CHECK(frame.pts == v->pts && frame.duration == v->duration);
    CHECK(frame.rgba.size() == 320 * 180 * 4 && frame.rgba == v->rgba);
    ++video;
  } else if (const auto* a = std::get_if<AudioBlock>(&*expected)) {
    const auto& block = std::get<AudioBlock>(*actual);
    CHECK(block.pts == a->pts && !block.pcm.empty() && block.pcm == a->pcm);
    ++audio;
  } else {
    CHECK(std::holds_alternative<End>(*actual) && range.audio_finished() && range.video_finished());
    CHECK(!range.next_audio_pts());
  }
  return true;
}

bool exercise(const std::filesystem::path& path) {
  LocalRanges source{std::ifstream(path, std::ios::binary)};
  CHECK(source.file && std::filesystem::file_size(path) == length);
  auto reference = open_avi(path);
  CHECK(reference && *reference);
  std::stop_source stop;
  stop.request_stop();
  const auto cancelled = std::unexpected(Error::cancelled);
  CHECK(open_range_avi(source.grant(), stop.get_token()) == cancelled && source.reads == 0);
  auto opened = open_range_avi(source.grant());
  CHECK(opened && *opened && source.header && source.index && !source.invalid);
  source.opening = false;
  auto& range = **opened;
  auto& local = **reference;
  const auto format = range.format();
  CHECK(format.width == 320 && format.height == 180 && format.duration == 6s);
  CHECK(format.channels == 2 && format.sample_rate == 48000 && format.video_start == 0us);
  const auto before = source.reads;
  CHECK(range.next(stop.get_token()) == cancelled && range.seek(2s, stop.get_token()) == cancelled);
  CHECK(source.reads == before);

  unsigned video = 0, audio = 0;
  for (unsigned i = 0; i < 301; ++i) CHECK(same_next(local, range, video, audio));
  CHECK(video == 150 && audio == 150 && range.audio_finished() && range.video_finished());
  CHECK(!source.invalid && source.reads > before);
  for (unsigned i = 0; i < 100; ++i) {
    Time at{(i * 750071U + 11U) % 6'000'000U};
    if (i < 6) at = i * 1s + 2230us; // PCM index 107.04 rounds up to 108.
    if (i == 6) at = 0us;
    if (i == 7) at = 6s - 1us;
    if (i == 99) at = 6s;
    CHECK(local.seek(at) && range.seek(at));
    video = audio = 0;
    CHECK(same_next(local, range, video, audio));
    if (at < 6s) CHECK(same_next(local, range, video, audio));
    CHECK(video == (at < 6s ? 1U : 0U));
    if (i < 6) CHECK(audio == 1);
  }
  CHECK(!source.invalid && range.audio_finished() && range.video_finished());
  return true;
}
} // namespace

int main() {
#ifdef _WIN32
  const auto* path = _wgetenv(L"CGPUI_MEDIA_FIXTURE");
#else
  const auto* path = std::getenv("CGPUI_MEDIA_FIXTURE");
#endif
  if (!path || !*path) {
    std::cout << "SKIP: set CGPUI_MEDIA_FIXTURE to a directory containing sync.avi\n";
    return 0;
  }
  if (!exercise(std::filesystem::path(path) / "sync.avi")) return 1;
  std::cout << "Range AVI: DIB=150 PCM=150 seek=100 EOS OK (local file transport)\n";
}
