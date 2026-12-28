#include "../../examples/pdf/fixture.hpp"
#include "../../examples/pdf/outline_fixture.hpp"
#include "../../examples/pdf/scene.hpp"
#include "cgpui/pdf/pdfium.hpp"

#include <chrono>
#include <iostream>

#define CHECK(...) do { if (!(__VA_ARGS__)) { std::cerr << __LINE__ << ": " #__VA_ARGS__ "\n"; return 1; } } while (false)

namespace {
namespace fs = std::filesystem;
struct Owned {
  fs::path path;
  ~Owned() {
    std::error_code ignored;
    fs::remove(path, ignored);
  }
};
} // namespace

int main() {
  const auto library = lab::pdf::environment("CGPUI_PDFIUM");
  if (library.empty()) {
    std::cout << "No CGPUI_PDFIUM configured; skipping the real PDFium outline test.\n";
    return 0;
  }
  const auto id = std::to_string(std::chrono::steady_clock::now().time_since_epoch().count());
  const auto path = fs::temp_directory_path() / ("cgpui-outline-" + id + ".pdf");
  CHECK(lab::pdf::write_outline_fixture(path));
  const Owned fixture{path};
  const auto plain = fs::temp_directory_path() / ("cgpui-plain-" + id + ".pdf");
  CHECK(lab::pdf::write_fixture(plain, 1));
  const Owned other{plain};

  auto provider = cgpui::pdf::make_pdfium_provider(library);
  CHECK(provider);
  auto& doc = **provider;
  CHECK(doc.open(path) && doc.page_count() == 3);
  const auto tree = doc.outline();
  CHECK(tree && tree->size() == 6);
  const auto& rows = *tree;
  CHECK(rows[0].depth == 0 && rows[0].title == "Blue Harbor" && rows[0].page == 0);
  CHECK(rows[1].depth == 0 && rows[1].title == "Field Notes" && !rows[1].page);
  CHECK(rows[2].depth == 1 && rows[2].title == "Green Trail" && rows[2].page == 1);
  CHECK(rows[3].depth == 2 && rows[3].title == "\xe7\xba\xa2\xe5\xb3\xb0 \xf0\x9f\x9a\x80" &&
        rows[3].page == 2);
  CHECK(rows[4].depth == 1 && rows[4].title == "Return to Harbor" && rows[4].page == 0);
  CHECK(rows[5].depth == 0 && rows[5].title == "External" && !rows[5].page);
  CHECK(doc.open(plain) && doc.page_count() == 1);
  const auto empty = doc.outline();
  CHECK(empty && empty->empty());
  CHECK(doc.open(path));
  const auto again = doc.outline();
  CHECK(again && again->size() == rows.size() && (*again)[3].title == rows[3].title);
  return 0;
}
