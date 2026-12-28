#include "mf_internal.hpp"

#include <bit>

namespace cgpui::media::mf {
namespace {

HRESULT output(IMFSourceReader& reader, DWORD stream, REFGUID major, REFGUID subtype) {
  ComPtr<IMFMediaType> type;
  if (FAILED(MFCreateMediaType(&type)) || FAILED(type->SetGUID(MF_MT_MAJOR_TYPE, major)) ||
      FAILED(type->SetGUID(MF_MT_SUBTYPE, subtype))) return E_FAIL;
  if (major == MFMediaType_Audio && FAILED(type->SetUINT32(MF_MT_AUDIO_BITS_PER_SAMPLE, 16)))
    return E_FAIL;
  // The reader supplies sample rate/channel count and native video size.
  return reader.SetCurrentMediaType(stream, nullptr, type.Get());
}

} // namespace

Result<void> Reader::configure(std::stop_token stop) {
  if (FAILED(source_->SetStreamSelection(MF_SOURCE_READER_ALL_STREAMS, FALSE)))
    return std::unexpected(Error::unsupported);
  for (DWORD index = 0; index < 128; ++index) {
    if (stop.stop_requested()) return std::unexpected(Error::cancelled);
    ComPtr<IMFMediaType> native;
    const auto hr = source_->GetNativeMediaType(index, 0, &native);
    if (hr == MF_E_INVALIDSTREAMNUMBER) break;
    GUID major{}, subtype{};
    if (FAILED(hr) || FAILED(native->GetMajorType(&major))) return std::unexpected(Error::corrupt);
    const bool audio = major == MFMediaType_Audio && audio_ == absent;
    const bool video = major == MFMediaType_Video && video_ == absent;
    if (!audio && !video) continue;
    if (FAILED(source_->SetStreamSelection(index, TRUE)) || FAILED(native->GetGUID(MF_MT_SUBTYPE, &subtype)))
      return std::unexpected(Error::unsupported);
    if (audio) {
      audio_ = index;
      if ((subtype != MFAudioFormat_PCM || MFGetAttributeUINT32(native.Get(), MF_MT_AUDIO_BITS_PER_SAMPLE, 0) != 16)
          && FAILED(output(*source_.Get(), index, major, MFAudioFormat_PCM)))
        return std::unexpected(Error::unsupported);
    } else {
      video_ = index;
      // Native DIB video needs no color-converter MFT. Some systems do
      // not expose RGB24 -> RGB32 as a Source Reader conversion.
      if (subtype != MFVideoFormat_RGB32 && subtype != MFVideoFormat_RGB24 &&
          FAILED(output(*source_.Get(), index, major, MFVideoFormat_RGB32)))
        return std::unexpected(Error::unsupported);
    }
    if (auto ok = describe(index, false); !ok) return ok;
    if (audio_ != absent && video_ != absent) break;
  }
  audio_done_ = audio_ == absent;
  video_done_ = video_ == absent;
  if (audio_done_ && video_done_) return std::unexpected(Error::unsupported);
  return {};
}

Result<void> Reader::describe(DWORD stream, bool changed) {
  ComPtr<IMFMediaType> type;
  GUID subtype{};
  if (FAILED(source_->GetCurrentMediaType(stream, &type)) || FAILED(type->GetGUID(MF_MT_SUBTYPE, &subtype)))
    return std::unexpected(Error::decode);
  if (stream == audio_) {
    const auto rate = MFGetAttributeUINT32(type.Get(), MF_MT_AUDIO_SAMPLES_PER_SECOND, 0);
    const auto channels = MFGetAttributeUINT32(type.Get(), MF_MT_AUDIO_NUM_CHANNELS, 0);
    if (subtype != MFAudioFormat_PCM || MFGetAttributeUINT32(type.Get(), MF_MT_AUDIO_BITS_PER_SAMPLE, 0) != 16 ||
        rate < 8000 || rate > 192000 || !channels || channels > 2 ||
        MFGetAttributeUINT32(type.Get(), MF_MT_AUDIO_BLOCK_ALIGNMENT, 2 * channels) != 2 * channels ||
        (changed && (rate != format_.sample_rate || channels != format_.channels)))
      return std::unexpected(Error::unsupported);
    format_.sample_rate = rate;
    format_.channels = channels;
    return {};
  }
  UINT32 w{}, h{};
  if (stream != video_ || (subtype != MFVideoFormat_RGB32 && subtype != MFVideoFormat_RGB24) ||
      FAILED(MFGetAttributeSize(type.Get(), MF_MT_FRAME_SIZE, &w, &h)) || !w || !h ||
      (changed && (w != format_.width || h != format_.height)))
    return std::unexpected(Error::unsupported);
  if (w > 8192 || h > 8192 || w * h > frame_limit / 4) return std::unexpected(Error::limit);
  layout_.bytes = subtype == MFVideoFormat_RGB32 ? 4 : 3;
  UINT32 stride{};
  if (SUCCEEDED(type->GetUINT32(MF_MT_DEFAULT_STRIDE, &stride)) && stride)
    layout_.stride = std::bit_cast<LONG>(stride);
  else if (FAILED(MFGetStrideForBitmapInfoHeader(subtype.Data1, w, &layout_.stride)))
    return std::unexpected(Error::unsupported);
  UINT32 n{}, d{};
  if (SUCCEEDED(MFGetAttributeRatio(type.Get(), MF_MT_FRAME_RATE, &n, &d)) && n && d)
    layout_.period = Time((1'000'000LL * d + n / 2) / n);
  format_.width = w;
  format_.height = h;
  return {};
}

} // namespace cgpui::media::mf
