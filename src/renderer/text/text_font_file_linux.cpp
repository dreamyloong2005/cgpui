#include "text_font_file_linux_internal.hpp"

#include <istream>
#include <limits>
#include <new>
#include <utility>

namespace cgpui {

FontFileSnapshot read_font_snapshot(std::istream& file) {
  if (!file.seekg(0, std::ios::end)) return {};
  const std::streamoff length = file.tellg();
  // Stay conservatively below INT_MAX. Check before narrowing, allocating,
  // or accepting a partial font as a cache entry.
  if (length <= 0 || length >= std::numeric_limits<int>::max() ||
      length > std::numeric_limits<std::streamsize>::max() || !file.seekg(0)) return {};
  const auto size = static_cast<unsigned int>(length);
  std::unique_ptr<char[]> bytes(new (std::nothrow) char[size]);
  if (!bytes || !file.read(bytes.get(), static_cast<std::streamsize>(length))) return {};
  if (file.peek() != std::char_traits<char>::eof() || file.bad()) return {};
  return {std::move(bytes), size};
}

} // namespace cgpui
