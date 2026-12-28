#include "pdfium_stub.hpp"

#include <iostream>
#include <iterator>
#include <limits>

#define CHECK(...) do { if (!(__VA_ARGS__)) { std::cerr << __LINE__ << ": " #__VA_ARGS__ "\n"; return 1; } } while (false)

namespace {
using namespace cgpui::pdf;
using namespace cgpui::pdf::pdfium;
using namespace cgpui::pdf::pdfium::stub;

constexpr unsigned codes[]{0, 'A', 0, 0xd83d, 0xde80, 0, 0xe9, 0x597d, 0x1f680, 0xd800, 0};
int first = 0, length = 0, count = 3, calls = 0;
std::stop_source stop;

auto bounds_library() {
  auto api = fake_library();
  api->FPDFText_CountChars = [](TextPage) { return static_cast<int>(std::size(codes)); };
  api->FPDFText_GetUnicode = [](TextPage, int i) { return codes[i]; };
  api->FPDFText_CountRects = [](TextPage, int start, int size) {
    ++calls;
    first = start;
    length = size;
    return count;
  };
  api->FPDFText_GetRect = [](TextPage, int i, double* l, double* t, double* r, double* b) {
    *l = 1;
    *t = i == 2 ? std::numeric_limits<double>::quiet_NaN() : 6;
    *r = i == 1 ? 1 : 3;
    *b = 4;
    return 1;
  };
  return api;
}
} // namespace

int main() {
  auto api = bounds_library();
  Provider provider(api);
  PdfDocumentProvider& doc = provider;
  CHECK(open_document(doc, "cgpui-text-"));
  const auto invalid = std::unexpected(PdfError::invalid_page);
  const auto unsupported = std::unexpected(PdfError::unsupported);
  const std::string expected = "A\xf0\x9f\x9a\x80\xc3\xa9\xe5\xa5\xbd\xf0\x9f\x9a\x80\xef\xbf\xbd";
  CHECK(doc.text(0) == expected && !layers);
  const auto boxes = doc.text_bounds(0, 1, 5);
  CHECK(boxes && boxes->size() == 1 && first == 3 && length == 2);
  const auto& box = boxes->front();
  CHECK(box.origin.x == .5 && box.origin.y == .125 && box.size.width == .25 && box.size.height == .25);
  CHECK(doc.text_bounds(0, 0, 1) && first == 1 && length == 1);
  CHECK(doc.text_bounds(0, 5, 10) && first == 6 && length == 2);
  CHECK(doc.text_bounds(0, 10, 14) && first == 8 && length == 1);
  CHECK(doc.text_bounds(0, 14, 17) && first == 9 && length == 1);
  CHECK(doc.text_bounds(0, 0, expected.size()) && first == 1 && length == 9);
  const int prior = calls;
  CHECK(doc.text_bounds(0, 2, 5) == invalid && doc.text_bounds(0, 1, 4) == invalid);
  CHECK(doc.text_bounds(0, 0, 6) == invalid && doc.text_bounds(0, 8, 10) == invalid);
  CHECK(doc.text_bounds(0, 14, 18) == invalid && doc.text_bounds(0, 1, 1) == invalid);
  CHECK(doc.text_bounds(0, 0, 4096) == invalid && doc.text_bounds(0, 0, 4097) == std::unexpected(PdfError::limit));
  CHECK(calls == prior && !layers);
  count = 0;
  const auto empty = doc.text_bounds(0, 0, 1);
  CHECK(empty && empty->empty());
  count = 256;
  CHECK(doc.text_bounds(0, 0, 1));
  count = 257;
  CHECK(doc.text_bounds(0, 0, 1) == std::unexpected(PdfError::limit));
  count = -1;
  CHECK(doc.text_bounds(0, 0, 1) == std::unexpected(PdfError::corrupt));
  const auto get_rect = api->FPDFText_GetRect;
  api->FPDFText_GetRect = nullptr;
  CHECK(doc.text_bounds(0, 0, 1) == unsupported && doc.text(0) == expected);
  api->FPDFText_GetRect = get_rect;
  api->FPDFText_CountRects = nullptr;
  CHECK(doc.text_bounds(0, 0, 1) == unsupported && doc.text(0) == expected);
  api->FPDFText_CountRects = [](TextPage, int, int) { stop.request_stop(); return 1; };
  CHECK(doc.text_bounds(0, 0, 1, stop.get_token()) == std::unexpected(PdfError::cancelled));
  api->FPDF_GetDocPermissions = [](Document) { return 0UL; };
  CHECK(doc.text_bounds(0, 0, 1) == unsupported && doc.text(0) == unsupported);
  CHECK(!layers);
  return 0;
}
