#include "../../examples/pdf/outline_fixture.hpp"

#include <array>
#include <charconv>
#include <chrono>
#include <fstream>
#include <iostream>
#include <iterator>
#include <string>
#include <string_view>

#define CHECK(...) do { if (!(__VA_ARGS__)) { std::cerr << __LINE__ << ": " #__VA_ARGS__ "\n"; return 1; } } while (false)

namespace {
namespace fs = std::filesystem;
using View = std::string_view;
using std::to_string;

struct Owned {
  fs::path path;
  ~Owned() {
    std::error_code ignored;
    fs::remove(path, ignored);
  }
};

std::string read_file(const fs::path& path) {
  std::ifstream file(path, std::ios::binary);
  return std::string(std::istreambuf_iterator<char>(file), {});
}

// Read the exact byte ranges from the PDF's xref table, without relying on a
// reader's ability to recover missing or incorrect offsets.
bool read_objects(View file, std::array<View, 16>& objects) {
  constexpr View header = "%PDF-1.4\n%\xe2\xe3\xcf\xd3\n";
  constexpr View prefix = "xref\n0 16\n0000000000 65535 f \n";
  const auto xref = file.find(prefix);
  if (!file.starts_with(header) || xref == View::npos) return false;
  auto rows = file.substr(xref + prefix.size());
  std::size_t next = header.size();
  for (std::size_t i = 1; i < objects.size(); ++i) {
    if (rows.size() < 20 || rows.substr(10, 10) != " 00000 n \n") return false;
    std::size_t offset = 0;
    const auto parsed = std::from_chars(rows.data(), rows.data() + 10, offset);
    if (parsed.ec != std::errc{} || parsed.ptr != rows.data() + 10 || offset != next) return false;
    const auto marker = to_string(i) + " 0 obj\n";
    if (!file.substr(offset).starts_with(marker)) return false;
    const auto begin = offset + marker.size();
    constexpr View end = "\nendobj\n";
    const auto stop = file.find(end, begin);
    if (stop == View::npos) return false;
    objects[i] = file.substr(begin, stop - begin);
    next = stop + end.size();
    rows.remove_prefix(20);
  }
  return next == xref && rows == "trailer\n<< /Size 16 /Root 1 0 R >>\nstartxref\n" +
                                 to_string(xref) + "\n%%EOF\n";
}
} // namespace

int main() {
  using lab::pdf::write_outline_fixture;
  const auto id = std::chrono::steady_clock::now().time_since_epoch().count();
  const auto path = fs::temp_directory_path() / ("cgpui-outline-" + to_string(id) + ".pdf");
  CHECK(write_outline_fixture(path));
  const Owned cleanup{path};
  const auto bytes = read_file(path);
  CHECK(!write_outline_fixture(path) && bytes == read_file(path));
  auto copy = path;
  copy += ".copy";
  CHECK(write_outline_fixture(copy));
  const Owned cleanup_copy{copy};
  CHECK(bytes == read_file(copy));

  std::array<View, 16> obj{};
  CHECK(read_objects(bytes, obj));
  CHECK(obj[1].contains("/Type /Catalog /Pages 2 0 R /Outlines 9 0 R"));
  CHECK(obj[2].contains("/Type /Pages /Count 3 /MediaBox [0 0 612 792]"));
  CHECK(obj[2].contains("/Kids [3 0 R 5 0 R 7 0 R]"));
  constexpr std::array<View, 3> colors{"0.10 0.44 0.88", "0.08 0.68 0.28", "0.88 0.18 0.22"};
  for (std::size_t page = 0; page < colors.size(); ++page) {
    const auto index = 3 + page * 2;
    CHECK(obj[index].contains("/Type /Page /Parent 2 0 R /Contents " + to_string(index + 1) + " 0 R"));
    const auto data = std::string(colors[page]) + " rg 0 0 612 792 re f";
    CHECK(obj[index + 1] == "<< /Length " + to_string(data.size()) + " >>\nstream\n" + data + "\nendstream");
  }

  CHECK(obj[9].contains("/Type /Outlines /First 10 0 R /Last 15 0 R /Count 6"));
  CHECK(obj[10].contains("/Title (Blue Harbor) /Parent 9 0 R /Next 11 0 R"));
  CHECK(obj[10].contains("/Dest [3 0 R /Fit]"));
  CHECK(obj[11].contains("/Title (Field Notes) /Parent 9 0 R /Prev 10 0 R /Next 15 0 R"));
  CHECK(obj[11].contains("/First 12 0 R /Last 14 0 R /Count 3"));
  CHECK(!obj[11].contains("/Dest") && !obj[11].contains("/A "));
  CHECK(obj[12].contains("/Title (Green Trail) /Parent 11 0 R /Next 14 0 R"));
  CHECK(obj[12].contains("/First 13 0 R /Last 13 0 R /Count 1"));
  CHECK(obj[12].contains("/A << /S /GoTo /D [5 0 R /Fit] >>"));
  CHECK(obj[13].contains("/Title <FEFF7EA25CF00020D83DDE80> /Parent 12 0 R"));
  CHECK(obj[13].contains("/Dest [7 0 R /Fit]"));
  CHECK(obj[14].contains("/Title (Return to Harbor) /Parent 11 0 R /Prev 12 0 R"));
  CHECK(obj[14].contains("/A << /S /GoTo /D [3 0 R /Fit] >>"));
  CHECK(obj[15].contains("/Title (External) /Parent 9 0 R /Prev 11 0 R"));
  CHECK(obj[15].contains("/A << /S /URI /URI (https://example.invalid/outline) >>"));
  CHECK(!obj[15].contains("/Dest") && !obj[15].contains("/GoTo"));
  return 0;
}
