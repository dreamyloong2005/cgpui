#include "cgpui/media/mjpeg.hpp"
#include "cgpui/media/range_mjpeg.hpp"
#include "../media_mjpeg/sync_picture.hpp"

#include <cstdlib>
#include <filesystem>
#include <fstream>
#include <iostream>

namespace {
using namespace cgpui::media;
using namespace std::chrono_literals;
#define CHECK(...) do { if (!(__VA_ARGS__)) { std::cerr << __LINE__ << ": " #__VA_ARGS__ "\n"; return false; } } while (false)

// Generated sync-mjpeg.avi: 150 variable-length pictures interleaved with
// stereo PCM and a trailing table containing one entry per packet.
constexpr std::uint64_t length = 1'214'058, movie = 324, table = length - 8 - 300 * 16;

struct LocalRanges {
  std::ifstream file;
  bool opening = true, linear = true;
  std::uint64_t cursor = movie;
  unsigned reads = 0;

  RangeGrant grant() {
    ReadRange read = [this](std::uint64_t first, std::span<std::uint8_t> dst, std::string_view etag,
                            std::stop_token stop) -> Result<RangeReply> {
      ++reads;
      if (stop.stop_requested() || etag != "\"sync-mjpg\"" || dst.empty() || dst.size() > 65536 ||
          first >= length || dst.size() > length - first) return std::unexpected(Error::io);
      const auto end = first + dst.size();
      if (opening) {
        if (first < table && end > movie) return std::unexpected(Error::io);
      } else {
        if (first < movie || end > table || (linear && first != cursor)) return std::unexpected(Error::io);
        cursor = end;
      }
      file.seekg(static_cast<std::streamoff>(first));
      if (!file.read(reinterpret_cast<char*>(dst.data()), static_cast<std::streamsize>(dst.size())))
        return std::unexpected(Error::io);
      return RangeReply{206, first, end - 1, length, dst.size(), "\"sync-mjpg\"", true};
    };
    return {true, length, "\"sync-mjpg\"", read, {}};
  }
};

bool pair(Decoder& local, Decoder& range, int n, bool partial) {
  const auto pts = n * 40ms + (partial ? 2230us : 0us);
  const auto audio_pts = n * 40ms + (partial ? 2250us : 0us);
  CHECK(range.next_audio_pts() == audio_pts && local.next_audio_pts() == audio_pts);
  CHECK(!range.video_finished() && !range.audio_finished());
  const auto video = range.next(), expected_video = local.next();
  CHECK(video && expected_video && std::holds_alternative<VideoFrame>(*video));
  const auto& frame = std::get<VideoFrame>(*video);
  const auto* ref = std::get_if<VideoFrame>(&*expected_video);
  CHECK(ref && frame.pts == pts && frame.duration == (n + 1) * 40ms - pts);
  CHECK(frame.pts == ref->pts && frame.duration == ref->duration && frame.rgba == ref->rgba);
  CHECK(mjpeg_sync::picture(frame, n) && range.next_audio_pts() == audio_pts);
  const auto audio = range.next(), expected_audio = local.next();
  CHECK(audio && expected_audio && std::holds_alternative<AudioBlock>(*audio));
  const auto& block = std::get<AudioBlock>(*audio);
  const auto* pcm = std::get_if<AudioBlock>(&*expected_audio);
  CHECK(pcm && block.pts == audio_pts && block.pts == pcm->pts && block.pcm == pcm->pcm);
  CHECK(block.pcm.size() == (partial ? 3624u : 3840u));
  CHECK(block.pcm[partial ? 0 : 216] == (n % 25 ? 0 : 2048));
  return true;
}

bool finished(Decoder& decoder) {
  CHECK(decoder.video_finished() && decoder.audio_finished() && !decoder.next_audio_pts());
  const auto end = decoder.next();
  return end && std::holds_alternative<End>(*end);
}

bool exercise(const std::filesystem::path& path) {
  CHECK(mjpeg_sync::fixture(path));
  LocalRanges source{std::ifstream(path, std::ios::binary)};
  auto local = open_avi_mjpeg(path);
  auto range = open_range_mjpeg(source.grant());
  CHECK(local && range && source.reads == 3);
  source.opening = false;
  const auto format = (*range)->format();
  CHECK(format.width == 128 && format.height == 80 && format.duration == 6s);
  CHECK(format.channels == 2 && format.sample_rate == 48000);
  for (int n = 0; n < 150; ++n) CHECK(pair(**local, **range, n, false));
  CHECK(finished(**local) && finished(**range) && source.cursor == table);
  source.linear = false;
  for (int i = 0; i < 100; ++i) {
    const auto before = source.reads;
    const int n = (149 + i * 47) % 150;
    const Time at = n * 40ms + 2230us;
    CHECK((*local)->seek(at) && (*range)->seek(at) && source.reads == before);
    CHECK(pair(**local, **range, n, true));
  }
  const auto before = source.reads;
  CHECK((*local)->seek(6s) && (*range)->seek(6s));
  CHECK(finished(**local) && finished(**range) && source.reads == before);
  return true;
}
} // namespace

int main() {
#ifdef _WIN32
  const auto* dir = _wgetenv(L"CGPUI_MJPEG_FIXTURE");
#else
  const auto* dir = std::getenv("CGPUI_MJPEG_FIXTURE");
#endif
  if (!dir || !*dir) {
    std::cout << "SKIP: set CGPUI_MJPEG_FIXTURE to the --mjpeg output directory\n";
    return 0;
  }
  if (!exercise(std::filesystem::path(dir) / "sync-mjpeg.avi")) return 1;
  std::cout << "Range MJPEG: MJPG=150 PCM=150 seek=100 EOS OK (local file transport)\n";
  return 0;
}
