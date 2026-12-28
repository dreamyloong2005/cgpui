#include "text/text_font_file_linux_internal.hpp"

#include <iostream>
#include <limits>
#include <sstream>
#include <string>
#include <string_view>

#define CHECK(x) do { if (!(x)) { std::cerr << __LINE__ << ": " #x "\n"; return 1; } } while (false)

namespace {
// Report a different length at measurement time to simulate a short
// read, growth, or an unsupported font without allocating a huge file.
struct File : std::stringbuf {
  File(std::string_view data, std::streamoff length)
      : std::stringbuf(std::string(data), std::ios::in), length(length) {}
  std::streamoff length;
  int reads = 0;

  pos_type seekoff(off_type off, std::ios_base::seekdir dir, std::ios_base::openmode which) override {
    if (!off && dir == std::ios::cur) return length;
    return std::stringbuf::seekoff(off, dir, which);
  }

  std::streamsize xsgetn(char* bytes, std::streamsize n) override {
    ++reads;
    return std::stringbuf::xsgetn(bytes, n);
  }
};
} // namespace

int main() {
  using cgpui::read_font_snapshot;
  constexpr std::string_view bytes("ttcf\0\x01\n\r\xff", 9);
  File file(bytes, bytes.size());
  std::istream stream(&file);
  const auto snapshot = read_font_snapshot(stream);
  file.str("changed");
  CHECK(file.reads == 1 && snapshot.bytes && snapshot.size == bytes.size());
  CHECK(std::string_view(snapshot.bytes.get(), snapshot.size) == bytes);
  for (std::streamoff length : {-1, 0, 8, 10, std::numeric_limits<int>::max()}) {
    File bad(bytes, length);
    std::istream input(&bad);
    const auto result = read_font_snapshot(input);
    CHECK(!result.bytes && !result.size);
    CHECK(bad.reads == (length == 8 || length == 10));
  }
  std::istringstream empty;
  CHECK(!read_font_snapshot(empty).bytes);
  return 0;
}
