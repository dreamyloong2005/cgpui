#include "cgpui/data_grid/tsv.hpp"

#include <iostream>
#include <limits>

#define CHECK(x) do { if (!(x)) { std::cerr << __LINE__ << ": " #x "\n"; return 1; } } while (false)

int main() {
  using namespace cgpui;
  const GridTsv table{2, 4, {"名字", "a\tb", "x\"y", "", "北京", "a\r\nb", "日\n月", ""}};
  const auto encoded = encode_grid_tsv(table);
  CHECK(encoded == "名字\t\"a\tb\"\t\"x\"\"y\"\t\r\n北京\t\"a\r\nb\"\t\"日\n月\"\t");
  for (const auto* tail : {"", "\n", "\r\n"}) {
    const auto decoded = decode_grid_tsv(*encoded + tail);
    CHECK(decoded && decoded->rows == 2 && decoded->columns == 4 && decoded->cells == table.cells);
  }
  CHECK(!decode_grid_tsv(*encoded, 7) && decode_grid_tsv(*encoded, 8));
  CHECK(!decode_grid_tsv("", 0));
  const auto empty = decode_grid_tsv("");
  CHECK(empty && empty->rows == 1 && empty->columns == 1 && empty->cells.front().empty());
  const auto blanks = decode_grid_tsv("one\n\n\n");
  CHECK(blanks && blanks->rows == 3 && blanks->columns == 1);
  const auto explicit_last = encode_grid_tsv(*blanks);
  CHECK(explicit_last && *explicit_last == "one\r\n\r\n\"\"");
  const auto again = decode_grid_tsv(*explicit_last);
  CHECK(again && again->cells == blanks->cells);
  CHECK(decode_grid_tsv("\t\n\t\n") && decode_grid_tsv("\"\"\"\"\t\"\""));
  for (const auto* invalid : {"1\t2\n3", "1\n2\t3", "\"x", "x\"y", "\"x\"y", "x\ry",
                              "x\r", "\x80", "\xc0\x80", "\xed\xa0\x80", "\xf4\x90\x80\x80"}) {
    CHECK(!decode_grid_tsv(invalid));
  }
  const std::string nul{"a\0b", 3};
  CHECK(!decode_grid_tsv(nul) && !encode_grid_tsv({1, 1, {nul}}));
  CHECK(!encode_grid_tsv({}) && !encode_grid_tsv({1, 2, {"a"}}));
  CHECK(!encode_grid_tsv({std::numeric_limits<std::size_t>::max(), 2, {}}));
  CHECK(decode_grid_tsv(std::string(65'535, '\t')));
  CHECK(!decode_grid_tsv(std::string(65'536, '\t'), 100'000));
  constexpr std::size_t limit = 4 * 1024 * 1024;
  GridTsv large{1, 1, {std::string(limit, 'x')}};
  CHECK(encode_grid_tsv(large) && decode_grid_tsv(large.cells[0]));
  large.cells[0][0] = '"';
  CHECK(!encode_grid_tsv(large));
  large.cells[0].push_back('x');
  CHECK(!decode_grid_tsv(large.cells[0]));
  return 0;
}
