#include "subtitle_file.hpp"

#include <fstream>

#ifdef _WIN32
#include <windows.h>
#endif

namespace lab::media {
namespace {
bool local(const std::filesystem::path& path) {
#ifdef _WIN32
  const auto& name = path.native();
  return name.size() >= 3 && name[1] == L':' && name.find(L':', 2) == std::wstring::npos &&
         GetDriveTypeW(path.root_path().c_str()) != DRIVE_REMOTE;
#else
  return path.is_absolute();
#endif
}
} // namespace

cgpui::media::Result<cgpui::media::Subtitles> load_srt(const std::filesystem::path& path) {
  using namespace cgpui::media;
  namespace fs = std::filesystem;
  std::error_code ec;
  if (path.empty() || path.native().contains(fs::path::value_type{})) return std::unexpected(Error::io);
  const auto absolute = fs::absolute(path, ec);
  if (ec || !local(absolute)) return std::unexpected(Error::io);
  const auto file = fs::canonical(absolute, ec);
  if (ec || !local(file) || !fs::is_regular_file(file, ec)) return std::unexpected(Error::io);
  const auto size = fs::file_size(file, ec);
  if (ec) return std::unexpected(Error::io);
  if (size > Subtitles::max_bytes) return std::unexpected(Error::limit);
  std::ifstream input(file, std::ios::binary);
  std::string data(static_cast<std::size_t>(size), '\0');
  if (!input.read(data.data(), static_cast<std::streamsize>(size)) ||
      input.peek() != std::char_traits<char>::eof() || input.bad()) return std::unexpected(Error::io);
  return Subtitles::parse_srt(data);
}

} // namespace lab::media
