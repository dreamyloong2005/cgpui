#include "mf_internal.hpp"

#include <cstring>
#include <utility>

namespace cgpui::media::mf {
namespace {

// Prefer a 2D lock, which gives us scanline zero and the actual signed
// pitch, not necessarily the packed stride from the negotiated type.
struct Locked {
  ComPtr<IMFMediaBuffer> buffer;
  ComPtr<IMF2DBuffer2> surface;
  BYTE* data = nullptr;
  DWORD length = 0;
  LONG stride = 0;
  std::uint64_t first = 0;
  bool locked = false;

  ~Locked() {
    if (!locked) return;
    if (surface) surface->Unlock2D();
    else buffer->Unlock();
  }

  Result<void> read(IMFSample& sample, DWORD limit, LONG pitch = 0, DWORD rows = 1) {
    DWORD total{};
    if (FAILED(sample.GetTotalLength(&total))) return std::unexpected(Error::decode);
    if (total > limit) return std::unexpected(Error::limit);
    if (FAILED(sample.ConvertToContiguousBuffer(&buffer))) return std::unexpected(Error::decode);
    if (pitch && SUCCEEDED(buffer.As(&surface))) {
      BYTE* top = nullptr;
      if (FAILED(surface->Lock2DSize(MF2DBuffer_LockFlags_Read, &top, &stride, &data, &length)))
        return std::unexpected(Error::decode);
      locked = true;
      first = reinterpret_cast<std::uintptr_t>(top) - reinterpret_cast<std::uintptr_t>(data);
    } else {
      if (FAILED(buffer->Lock(&data, nullptr, &length))) return std::unexpected(Error::decode);
      locked = true;
      stride = pitch;
      if (pitch < 0) first = -static_cast<std::int64_t>(pitch) * (rows - 1);
    }
    if (length > limit) return std::unexpected(Error::limit);
    if (!data || first >= length) return std::unexpected(Error::corrupt);
    return {};
  }
};

} // namespace

Result<Sample> Reader::audio_block(IMFSample& sample, Time pts) {
  Locked data;
  if (auto ok = data.read(sample, pcm_limit); !ok) return std::unexpected(ok.error());
  if (data.length % (format_.channels * sizeof(std::int16_t))) return std::unexpected(Error::corrupt);
  AudioBlock out{.pts = pts};
  out.pcm.resize(data.length / sizeof(std::int16_t));
  std::memcpy(out.pcm.data(), data.data, data.length);
  return Sample{std::move(out)};
}

Result<Sample> Reader::video_frame(IMFSample& sample, Time pts, std::stop_token stop) {
  const auto w = format_.width, h = format_.height;
  Locked data;
  if (auto ok = data.read(sample, frame_limit, layout_.stride, h); !ok) return std::unexpected(ok.error());
  const std::int64_t first = static_cast<std::int64_t>(data.first);
  const std::int64_t row = w * layout_.bytes;
  const std::int64_t stride = data.stride;
  const auto last = first + stride * (h - 1);
  if ((stride > -row && stride < row) || last < 0 || last + row > data.length || first + row > data.length)
    return std::unexpected(Error::corrupt);
  LONGLONG duration{};
  VideoFrame out{.pts = pts, .duration = layout_.period};
  if (SUCCEEDED(sample.GetSampleDuration(&duration)) && duration >= 10)
    out.duration = Time(duration / 10);
  if (out.duration <= Time::zero()) return std::unexpected(Error::corrupt);
  out.rgba.resize(w * h * 4);
  for (std::uint32_t y = 0; y < h; ++y) {
    if (stop.stop_requested()) return std::unexpected(Error::cancelled);
    auto src = data.data + (first + stride * y);
    auto dst = out.rgba.data() + y * w * 4;
    for (std::uint32_t x = 0; x < w; ++x, src += layout_.bytes, dst += 4) {
      dst[0] = src[2];
      dst[1] = src[1];
      dst[2] = src[0];
      dst[3] = 255;
    }
  }
  return Sample{std::move(out)};
}

} // namespace cgpui::media::mf
