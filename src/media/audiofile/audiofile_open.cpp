#include "audiofile_internal.hpp"

#include <CoreFoundation/CoreFoundation.h>
#include <cmath>
#include <sys/mount.h>
#include <sys/stat.h>

namespace cgpui::media::audiofile {
namespace {

bool property(ExtAudioFileRef file, ExtAudioFilePropertyID id, auto& value) {
  UInt32 bytes = sizeof(value);
  return ExtAudioFileGetProperty(file, id, &bytes, &value) == noErr && bytes == sizeof(value);
}

bool underlying(AudioFileID file, AudioFilePropertyID id, auto& value) {
  UInt32 bytes = sizeof(value);
  return AudioFileGetProperty(file, id, &bytes, &value) == noErr && bytes == sizeof(value);
}

} // namespace

Reader::~Reader() {
  if (file_) ExtAudioFileDispose(file_);
}

Result<void> Reader::start(const std::filesystem::path& path, std::stop_token stop) {
  const auto& name = path.native();
  if (name.empty() || name.contains('\0') || name.contains("://") || name.starts_with("//"))
    return std::unexpected(Error::io);
  std::error_code ec;
  const auto file = std::filesystem::canonical(path, ec);
  struct stat info{};
  struct statfs volume{};
  if (ec || ::stat(file.c_str(), &info) || !S_ISREG(info.st_mode) ||
      ::statfs(file.c_str(), &volume) || !(volume.f_flags & MNT_LOCAL))
    return std::unexpected(Error::io);
  if (info.st_size <= 0) return std::unexpected(Error::corrupt);
  if (info.st_size > 8LL * 1024 * 1024 * 1024) return std::unexpected(Error::limit);
  if (stop.stop_requested()) return std::unexpected(Error::cancelled);
  // Use a filesystem representation, not a URL string parser. The trusted
  // file must remain in place while AudioToolbox opens and reads it.
  const auto url = CFURLCreateFromFileSystemRepresentation(
      kCFAllocatorDefault, reinterpret_cast<const UInt8*>(file.c_str()),
      static_cast<CFIndex>(file.native().size()), false);
  if (!url) return std::unexpected(Error::io);
  const auto status = ExtAudioFileOpenURL(url, &file_);
  CFRelease(url);
  if (stop.stop_requested()) return std::unexpected(Error::cancelled);
  if (status == kAudioFileUnsupportedFileTypeError || status == kAudioFileUnsupportedDataFormatError)
    return std::unexpected(Error::unsupported);
  if (status == kAudioFileInvalidFileError) return std::unexpected(Error::corrupt);
  if (status != noErr || !file_) return std::unexpected(Error::io);
  if (auto ok = configure(static_cast<std::uint64_t>(info.st_size)); !ok) return ok;
  if (stop.stop_requested()) return std::unexpected(Error::cancelled);
  return position(0, stop);
}

Result<void> Reader::configure(std::uint64_t size) {
  AudioFileID underlying_file = nullptr; // Borrowed from file_.
  AudioFileTypeID type{};
  AudioStreamBasicDescription source{};
  if (!property(file_, kExtAudioFileProperty_AudioFile, underlying_file) || !underlying_file ||
      !underlying(underlying_file, kAudioFilePropertyFileFormat, type) ||
      !property(file_, kExtAudioFileProperty_FileDataFormat, source))
    return std::unexpected(Error::decode);
  const auto rate = source.mSampleRate;
  const auto channels = source.mChannelsPerFrame;
  if ((type != kAudioFileWAVEType && type != kAudioFileAIFFType && type != kAudioFileCAFType) ||
      source.mFormatID != kAudioFormatLinearPCM || source.mBitsPerChannel != 16 ||
      !(source.mFormatFlags & kAudioFormatFlagIsSignedInteger) ||
      (source.mFormatFlags & (kAudioFormatFlagIsFloat | kAudioFormatFlagIsNonInterleaved)) ||
      channels < 1 || channels > 2 || !std::isfinite(rate) || rate < 8000 || rate > 192000 ||
      std::trunc(rate) != rate || source.mFramesPerPacket != 1 ||
      source.mBytesPerFrame != channels * 2 || source.mBytesPerPacket != source.mBytesPerFrame)
    return std::unexpected(Error::unsupported);

  SInt64 offset = 0;
  UInt64 bytes = 0;
  if (!property(file_, kExtAudioFileProperty_FileLengthFrames, frames_) ||
      !underlying(underlying_file, kAudioFilePropertyDataOffset, offset) ||
      !underlying(underlying_file, kAudioFilePropertyAudioDataByteCount, bytes))
    return std::unexpected(Error::decode);
  format_.sample_rate = static_cast<std::uint32_t>(rate);
  format_.channels = channels;
  if (frames_ > 7LL * 24 * 3600 * format_.sample_rate) return std::unexpected(Error::limit);
  if (frames_ <= 0 || offset < 0 || bytes > size || static_cast<UInt64>(offset) > size - bytes ||
      static_cast<UInt64>(frames_) * source.mBytesPerFrame != bytes)
    return std::unexpected(Error::corrupt);
  format_.duration = Time(frames_ * 1'000'000 / format_.sample_rate);

  // Same channels, sample rate and precision. Only endian conversion may be needed.
  auto client = source;
  client.mFormatFlags = kAudioFormatFlagsNativeEndian | kAudioFormatFlagIsSignedInteger | kAudioFormatFlagIsPacked;
  if (ExtAudioFileSetProperty(file_, kExtAudioFileProperty_ClientDataFormat, sizeof(client), &client) != noErr)
    return std::unexpected(Error::unsupported);
  return {};
}

} // namespace cgpui::media::audiofile

namespace cgpui::media {

Result<std::unique_ptr<Decoder>> open_audiofile(const std::filesystem::path& path, std::stop_token stop) try {
  if (stop.stop_requested()) return std::unexpected(Error::cancelled);
  auto reader = std::make_unique<audiofile::Reader>();
  const auto ready = reader->start(path, stop);
  if (stop.stop_requested()) return std::unexpected(Error::cancelled);
  if (!ready) return std::unexpected(ready.error());
  return reader;
} catch (const std::bad_alloc&) {
  return std::unexpected(Error::limit);
} catch (const std::filesystem::filesystem_error&) {
  return std::unexpected(Error::io);
}

} // namespace cgpui::media
