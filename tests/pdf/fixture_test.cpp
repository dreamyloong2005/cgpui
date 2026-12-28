#include "../../examples/pdf/fixture.hpp"

#include <charconv>
#include <chrono>
#include <fstream>
#include <iostream>
#include <iterator>
#include <string>
#include <string_view>
#include <vector>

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

bool number(View bytes, std::size_t& value) {
  const auto end = bytes.data() + bytes.size();
  const auto result = std::from_chars(bytes.data(), end, value);
  return result.ec == std::errc{} && result.ptr == end;
}

// Check byte addresses and stream lengths independently of PDFium. A
// permissive parser may silently reconstruct a broken cross-reference table.
bool valid(View file, unsigned pages) {
  if (!file.starts_with("%PDF-1.4\n") || !file.ends_with("\n%%EOF\n")) return false;
  const auto start = file.rfind("startxref\n");
  std::size_t table = 0;
  if (start == View::npos || !number(file.substr(start + 10, file.size() - start - 17), table) ||
      table >= start) return false;
  const auto count = 4 + pages * 3;
  const auto prefix = "xref\n0 " + to_string(count) + "\n0000000000 65535 f \n";
  auto rows = file.substr(table, start - table);
  if (!rows.starts_with(prefix)) return false;
  rows.remove_prefix(prefix.size());
  std::vector<std::size_t> offsets(count + 1);
  for (unsigned i = 1; i < count; ++i) {
    if (rows.size() < 20 || rows.substr(10, 10) != " 00000 n \n" ||
        !number(rows.substr(0, 10), offsets[i]) || offsets[i] <= offsets[i - 1] || offsets[i] >= table ||
        !file.substr(offsets[i]).starts_with(to_string(i) + " 0 obj\n")) return false;
    rows.remove_prefix(20);
  }
  if (rows != "trailer\n<< /Size " + to_string(count) + " /Root 1 0 R >>\n") return false;
  offsets[count] = table;
  const auto object = [&](unsigned id) { return file.substr(offsets[id], offsets[id + 1] - offsets[id]); };
  if (!object(1).contains("/Pages 2 0 R") || !object(2).contains("/Count " + to_string(pages) + " ") ||
      !object(2).contains("/MediaBox [0 0 612 792]") || !object(3).contains("/BaseFont /Helvetica"))
    return false;
  std::string kids = "/Kids [";
  for (unsigned n = 1; n <= pages; ++n) {
    const auto id = 4 + (n - 1) * 3;
    kids += to_string(id) + " 0 R ";
    if (!object(id).contains("/Contents " + to_string(id + 1) + " 0 R") ||
        !object(id).contains("/Annots [" + to_string(id + 2) + " 0 R]")) return false;
    const auto stream = object(id + 1);
    const auto begin = stream.find("\nstream\n"), end = stream.rfind("\nendstream\n");
    if (begin == View::npos || end == View::npos || begin + 8 >= end ||
        !stream.contains("/Length " + to_string(end - begin - 8) + " >>")) return false;
    const auto data = stream.substr(begin + 8, end - begin - 8);
    if (!data.contains("(CGPUI Page " + to_string(n) + ") Tj")) return false;
    if (n == 1 && !data.starts_with("0.10 0.44 0.88 rg 50 632 512 120 re f")) return false;
    if (n > 1 && n == pages && !data.starts_with("0.88 0.18 0.22 rg 50 632 512 120 re f")) return false;
    const auto annot = object(id + 2);
    if (!annot.contains("/Subtype /Link") || !annot.contains("/Rect [68 106 278 126]") ||
        !annot.contains("/S /URI /URI (https://example.invalid/page/" + to_string(n) + ")")) return false;
  }
  return object(2).contains(kids + "]");
}
} // namespace

int main() {
  using lab::pdf::write_fixture;
  const auto id = std::chrono::steady_clock::now().time_since_epoch().count();
  const auto path = fs::temp_directory_path() / ("cgpui-fixture-" + to_string(id) + ".pdf");
  CHECK(!write_fixture(path, 0) && !write_fixture(path, 301) && !fs::exists(path));
  CHECK(write_fixture(path));
  const Owned cleanup{path};
  const auto bytes = read_file(path);
  CHECK(valid(bytes, 300));
  CHECK(!write_fixture(path, 2) && bytes == read_file(path));
  for (auto pages : {1U, 2U, 17U}) {
    auto shorter = path;
    shorter += "." + to_string(pages);
    CHECK(write_fixture(shorter, pages));
    const Owned small{shorter};
    CHECK(valid(read_file(shorter), pages));
  }
  return 0;
}
