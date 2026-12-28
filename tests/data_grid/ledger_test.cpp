#include "../../examples/data_grid/ledger.hpp"

#include <array>
#include <chrono>
#include <fstream>
#include <iostream>
#include <random>

#define CHECK(x) do { if (!(x)) { std::cerr << __LINE__ << ": " #x "\n"; return 1; } } while (false)

namespace {
namespace fs = std::filesystem;
using lab::grid::Ledger;
using namespace cgpui;

struct OwnedFile {
  fs::path path;
  ~OwnedFile() {
    std::error_code ignored;
    fs::remove(path, ignored);
  }
};

bool rejected(const fs::path& file) {
  try {
    Ledger ledger(file);
    return false;
  } catch (const std::exception&) {
    return true;
  }
}

bool overwrite(const fs::path& file, std::streamoff offset, char byte) {
  std::fstream out(file, std::ios::binary | std::ios::in | std::ios::out);
  out.seekp(offset).put(byte);
  out.close();
  return static_cast<bool>(out);
}
} // namespace

int main() {
  const auto file = fs::temp_directory_path() /
      ("cgpui-ledger-" + std::to_string(std::chrono::steady_clock::now().time_since_epoch().count()));
  CHECK(!Ledger::create(file, 0) && !Ledger::create(file, 1'000'001));
  CHECK(Ledger::create(file, 4097));
  OwnedFile cleanup{file};
  CHECK(!Ledger::create(file, 1));
  const Ledger ledger(file);
  CHECK(ledger.count() == 4097 && ledger.columns().size() == 5);
  for (const auto& column : ledger.columns()) {
    CHECK(column.read_only == (column.id == 1));
    CHECK(column.sortable == (column.id == 1));
  }

  constexpr std::array<RowId, 4> page{4097, 64, 65, 1};
  constexpr std::array<ColumnId, 3> projection{5, 1, 2};
  const std::vector<std::string> expected{
      "Batch 65", "4097", "Account 4097", "Batch 1", "64", "Account 64",
      "Batch 2", "65", "Account 65", "Batch 1", "1", "Account 1"};
  CHECK(ledger.read(page, projection, {}) == expected);
  constexpr std::array<ColumnId, 1> ids{1};
  std::mt19937 rng(641);
  std::array<RowId, 128> shuffled;
  for (auto& row : shuffled) row = 1 + rng() % ledger.count();
  const auto records = ledger.read(shuffled, ids, {});
  CHECK(records.size() == shuffled.size());
  for (std::size_t i = 0; i < records.size(); ++i) CHECK(records[i] == std::to_string(shuffled[i]));

  std::stop_source cancel;
  cancel.request_stop();
  CHECK(ledger.read(page, projection, cancel.get_token()).empty());
  CHECK(ledger.read({}, ids, {}).empty() && ledger.read(page, {}, {}).empty());
  CHECK(ledger.read(std::array<RowId, 2>{1, 4098}, ids, {}).empty());
  CHECK(ledger.read(std::array<RowId, 1>{0}, ids, {}).empty());
  CHECK(ledger.read(page, std::array<ColumnId, 1>{6}, {}).empty());
  CHECK(ledger.read(page, std::array<ColumnId, 1>{0}, {}).empty());
  CHECK(ledger.read(std::vector<RowId>(22'000, 1), projection, {}).empty());

  // Prove the values are fetched from disk, not regenerated from a row ID.
  constexpr std::streamoff header = 23, record = 96;
  CHECK(overwrite(file, header + 11, 'X'));
  CHECK(ledger.read(page, projection, {}).back() == "Xccount 1");
  // Corrupt the last key: unrelated pages still load, the mixed page is rejected.
  CHECK(overwrite(file, header + 4096 * record, '9'));
  CHECK(ledger.read(std::array<RowId, 2>{1, 2}, ids, {}).size() == 2);
  CHECK(ledger.read(std::array<RowId, 2>{1, 4097}, ids, {}).empty());
  CHECK(overwrite(file, 0, '?'));
  CHECK(rejected(file) && ledger.read(page, projection, {}).empty());
  CHECK(overwrite(file, 0, 'C'));
  fs::resize_file(file, fs::file_size(file) - 1);
  CHECK(rejected(file) && ledger.read(std::array<RowId, 1>{1}, ids, {}).empty());
  return 0;
}
