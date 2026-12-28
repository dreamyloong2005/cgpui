#include "mf_internal.hpp"

#include <string>

namespace cgpui::media::mf {

Reader::~Reader() {
  source_.Reset();
  if (mf_) MFShutdown();
  if (com_) CoUninitialize();
}

Format Reader::format() const { return format_; }
bool Reader::audio_finished() const { return audio_done_; }
bool Reader::video_finished() const { return video_done_; }

Result<void> Reader::start(const std::filesystem::path& file, std::stop_token stop) {
  if (FAILED(CoInitializeEx(nullptr, COINIT_MULTITHREADED))) return std::unexpected(Error::unavailable);
  com_ = true; // S_FALSE still pairs with CoUninitialize.
  if (FAILED(MFStartup(MF_VERSION, MFSTARTUP_LITE))) return std::unexpected(Error::unavailable);
  mf_ = true;
  if (stop.stop_requested()) return std::unexpected(Error::cancelled);
  ComPtr<IMFByteStream> data;
  if (FAILED(MFCreateFile(MF_ACCESSMODE_READ, MF_OPENMODE_FAIL_IF_NOT_EXIST,
                          MF_FILEFLAGS_NONE, file.c_str(), &data))) return std::unexpected(Error::io);
  if (stop.stop_requested()) return std::unexpected(Error::cancelled);
  ComPtr<IMFAttributes> config;
  if (FAILED(MFCreateAttributes(&config, 2)) ||
      FAILED(config->SetUINT32(MF_SOURCE_READER_ENABLE_VIDEO_PROCESSING, TRUE)) ||
      FAILED(config->SetUINT32(MF_SOURCE_READER_DISABLE_DXVA, TRUE)))
    return std::unexpected(Error::unavailable);
  const auto opened = MFCreateSourceReaderFromByteStream(data.Get(), config.Get(), &source_);
  if (stop.stop_requested()) return std::unexpected(Error::cancelled);
  if (FAILED(opened)) {
    if (opened == MF_E_UNSUPPORTED_BYTESTREAM_TYPE || opened == MF_E_TOPO_CODEC_NOT_FOUND)
      return std::unexpected(Error::unsupported);
    return std::unexpected(Error::corrupt);
  }
  PROPVARIANT duration{};
  const auto hr = source_->GetPresentationAttribute(MF_SOURCE_READER_MEDIASOURCE, MF_PD_DURATION, &duration);
  if (SUCCEEDED(hr) && duration.vt == VT_UI8)
    format_.duration = Time(static_cast<Time::rep>(duration.uhVal.QuadPart / 10));
  PropVariantClear(&duration);
  if (format_.duration <= Time::zero()) return std::unexpected(Error::unsupported);
  return configure(stop);
}

} // namespace cgpui::media::mf

namespace cgpui::media {

Result<std::unique_ptr<Decoder>> open_mf(const std::filesystem::path& path, std::stop_token stop) try {
  if (stop.stop_requested()) return std::unexpected(Error::cancelled);
  // Do not pass a URL or device path to a source resolver. Only open
  // ordinary files on a local drive, including Unicode and relative names.
  const auto local = [](const std::filesystem::path& file) {
    const auto& name = file.native();
    return name.size() >= 3 && name[1] == L':' &&
           name.find(L':', 2) == std::wstring::npos &&
           GetDriveTypeW(file.root_path().c_str()) != DRIVE_REMOTE;
  };
  std::error_code ec;
  if (path.empty() || path.native().contains(L'\0')) return std::unexpected(Error::io);
  const auto absolute = std::filesystem::absolute(path, ec);
  if (ec || !local(absolute)) return std::unexpected(Error::io);
  const auto file = std::filesystem::canonical(absolute, ec);
  if (ec || !local(file) || !std::filesystem::is_regular_file(file, ec)) return std::unexpected(Error::io);
  auto reader = std::make_unique<mf::Reader>();
  const auto status = reader->start(file, stop);
  if (stop.stop_requested()) return std::unexpected(Error::cancelled);
  if (!status) return std::unexpected(status.error());
  return reader;
} catch (const std::bad_alloc&) {
  return std::unexpected(Error::limit);
}

} // namespace cgpui::media
